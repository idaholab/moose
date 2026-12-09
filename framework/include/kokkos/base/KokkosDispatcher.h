//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "KokkosHeader.h"
#include "KokkosThread.h"
#include "KokkosPrecomputeHookTraits.h"
#include "KokkosDenseADReal.h"

#include <atomic>
#include <map>
#include <tuple>
#include <typeindex>
#include <type_traits>
#include <vector>

namespace Moose::Kokkos
{

using Policy = ::Kokkos::RangePolicy<ExecSpace, ::Kokkos::IndexType<ThreadID>>;

/**
 * The team policy of an operation, whose teams share per-team scratch memory and synchronize
 * with barriers
 */
template <typename Operation>
using TeamPolicy = ::Kokkos::TeamPolicy<ExecSpace, Operation, ::Kokkos::IndexType<ThreadID>>;

/**
 * The team handle passed to the team operations of a functor
 */
template <typename Operation>
using TeamMember = typename TeamPolicy<Operation>::member_type;

/**
 * Function tag of a loop compiled for one deformation. The instantiation on the reference
 * configuration compiles out the displaced geometry of its Datum.
 * @tparam Loop The function tag of the loop
 * @tparam displaced Whether the loop runs on the current configuration
 */
template <typename Loop, bool displaced>
struct DeformationLoop
{
};

/**
 * Untyped team policy description, from which a team dispatcher builds the policy of its operation
 */
struct TeamLaunch
{
  /// Number of teams
  ThreadID league_size = 0;
  /// Number of threads per team, or zero for the backend default
  unsigned int team_size = 0;
  /// Per-team level-0 scratch memory in bytes
  std::size_t scratch_bytes = 0;
  /// Index of the kernel variant of the operation that the launch dispatches, or zero for an
  /// operation of one kernel. The tuner searches the variants together with the team shape.
  unsigned int variant = 0;
  /// Number of quadrature points per chunk of the scratch of an element or side, or zero for an
  /// operation without chunks. The tuner searches the chunk together with the team shape.
  unsigned int qp_chunk = 0;
  /// Number of element threads, see ElemThreads, or zero for an operation without elements or
  /// sides. The tuner searches it together with the team shape.
  unsigned int elem_threads = 0;
};

/**
 * Range policy description of a dispatch over a range of items
 */
struct RangeLaunch
{
  /// Number of threads. Each thread processes the items at a stride of this number, so a count
  /// below the item count caps the CUDA blocks of the launch and thus the blocks resident on a
  /// streaming multiprocessor.
  ThreadID threads = 0;
};

/// Team dispatch inputs that determine the candidate launches: the number of elements or sides of
/// a block, the number of blocks, the number of threads that one element or side needs, and the
/// scratch reals of one
using TeamLaunchShape = std::tuple<ThreadID, ThreadID, unsigned int, unsigned int>;

/**
 * Runtime choice among the candidate launches of one shape of an operation. The tuner times the
 * device work of one dispatch of each candidate and keeps the fastest one for the later
 * dispatches. The time against the launch parameters depends on the kernel and the sparsity
 * pattern and is not unimodal, so the tuner times every candidate. Each timed dispatch does real
 * work, so tuning costs only the excess time of the slower candidates. After the tuner has timed
 * its candidates, more candidates can refine the fastest one.
 * @tparam Launch The launch description, TeamLaunch or RangeLaunch
 */
template <typename Launch>
class LaunchTuner
{
public:
  /**
   * Get whether the tuner has candidates
   */
  bool empty() const { return _candidates.empty(); }
  /**
   * Set the candidates and start to tune
   * @param candidates The candidate launches, at least one
   */
  void setCandidates(std::vector<Launch> candidates);
  /**
   * Add candidates and time them. The tuner keeps the times of the earlier candidates.
   * @param candidates The added candidate launches
   */
  void addCandidates(std::vector<Launch> candidates);
  /**
   * Get whether the tuner has timed every candidate
   */
  bool tuned() const { return _timed == _candidates.size(); }
  /**
   * Get the number of candidate sets that the tuner has received
   */
  unsigned int candidateSets() const { return _sets; }
  /**
   * Get the launch of the next dispatch
   */
  const Launch & launch() const { return _candidates[_current]; }
  /**
   * Run a dispatch of the current launch, time it while the tuner tunes, and wait for its
   * completion
   * @param dispatch The callable that enqueues the launch. It must not wait for the device.
   */
  template <typename Dispatch>
  void run(Dispatch && dispatch);

private:
  /**
   * Record the time of a dispatch of the current launch and select the next launch
   * @param seconds The time of the dispatch
   */
  void record(double seconds);

  /// Candidate launches
  std::vector<Launch> _candidates;
  /// Time of the dispatch of each timed candidate
  std::vector<double> _seconds;
  /// Index of the candidate of the next dispatch
  std::size_t _current = 0;
  /// Number of timed candidates
  std::size_t _timed = 0;
  /// Whether the kernel has run. The first run also loads the kernel, so it is not timed.
  bool _warm = false;
  /// Number of candidate sets
  unsigned int _sets = 0;
};

/**
 * Timer of the device work that the host enqueues between start() and stop(). On CUDA, a host
 * function holds the stream until stop(), so the device runs the enqueued work back to back between
 * two events. The time then excludes the host time to enqueue the work, whose jitter can exceed the
 * time differences of short kernels. Other backends time the host wall clock.
 */
class DispatchTimer
{
public:
  DispatchTimer();
  ~DispatchTimer();
  /**
   * Start to time the work that the host enqueues next
   */
  void start();
  /**
   * Stop the timer and wait for the timed work
   * @returns The time of the work in seconds
   */
  double stop();

private:
#if defined(MOOSE_ENABLE_KOKKOS_GPU) && defined(KOKKOS_ENABLE_CUDA)
  /// Stream of the default execution space instance
  cudaStream_t _stream;
  /// Events before and after the timed work
  cudaEvent_t _start;
  cudaEvent_t _end;
  /// Whether the host function may release the stream
  std::atomic<bool> _open{false};
  /// Whether the host function holds or may hold the stream
  bool _holding = false;
#else
  ::Kokkos::Timer _timer;
#endif
};

using TeamLaunchTuner = LaunchTuner<TeamLaunch>;
using RangeLaunchTuner = LaunchTuner<RangeLaunch>;

template <typename Launch>
template <typename Dispatch>
void
LaunchTuner<Launch>::run(Dispatch && dispatch)
{
  if (_timed == _candidates.size() || !_warm)
  {
    dispatch(launch());
    ::Kokkos::fence();
    _warm = true;
    return;
  }

  DispatchTimer timer;
  timer.start();
  dispatch(launch());
  record(timer.stop());
}

/**
 * Number of reals that one row of the shared memory banks holds, which is also the number of
 * threads whose real loads one shared memory transaction serves without a bank conflict. NVIDIA
 * shared memory and AMD CDNA1-3 LDS have 32 banks of 4 bytes, and other GPU backends use the same
 * value. A host backend has no banks, and its value of 1 makes the bank row alignment and padding
 * no-ops.
 */
#ifdef MOOSE_ENABLE_KOKKOS_GPU
inline constexpr unsigned int reals_per_shmem_bank_row = 32 * 4 / sizeof(Real);
#else
inline constexpr unsigned int reals_per_shmem_bank_row = 1;
#endif
static_assert((reals_per_shmem_bank_row & (reals_per_shmem_bank_row - 1)) == 0,
              "The shared memory bank row must hold a power of two of reals");

/**
 * Get the smallest scratch stride of at least a number of reals that is coprime with the shared
 * memory bank row. The reals at one offset of consecutive strides then fall in distinct banks.
 * @param reals The number of reals of one stride
 */
KOKKOS_INLINE_FUNCTION constexpr unsigned int
shmemBankStride(const unsigned int reals)
{
  // The bank row is a power of two, so the coprime strides are the odd ones
  return reals_per_shmem_bank_row > 1 ? reals | 1u : reals;
}

/**
 * Get the warp rounds of a stage loop of a team, summed over the warps of the team. The element
 * threads of an element or side stride over its items: element thread r takes items r, r + s,
 * ..., with s the element thread count. A warp runs a round while one of its threads has an item
 * left, so the thread of the lowest rank of a warp sets the rounds of the warp.
 * @param team_size The number of threads of the team, a multiple of the element thread count
 * @param elem_threads The number of element threads
 * @param warp_size The number of threads of a warp
 * @param n_items The number of items of an element or side
 */
std::size_t stageWarpRounds(unsigned int team_size,
                            unsigned int elem_threads,
                            unsigned int warp_size,
                            unsigned int n_items);

/**
 * Cost of a team launch of an assembly by which the launch tuner ranks the element thread counts
 * of its launches
 */
struct ElemThreadsCost
{
  /// Warp rounds of the stage loops, summed over the stages and the warps of a team, times the
  /// league size
  std::size_t rounds = 0;
  /// Busy threads: the most threads with an item, over the stages, of the teams resident on a
  /// streaming multiprocessor
  std::size_t busy = 0;
};

/**
 * Get the cost of a team launch of an assembly
 * @param launch The launch, with its element thread count
 * @param resident_teams The number of teams of the launch resident on a streaming multiprocessor
 * @param stage_items The number of items of an element or side of each stage loop
 * @param warp_size The number of threads of a warp
 */
ElemThreadsCost elemThreadsCost(const TeamLaunch & launch,
                                unsigned int resident_teams,
                                const std::vector<unsigned int> & stage_items,
                                unsigned int warp_size);

/**
 * Get the costs that no other cost dominates. A cost dominates another one with at most its
 * rounds and at least its busy threads, and fewer rounds or more busy threads. Equal costs dominate
 * neither, so the result keeps each of them.
 * @param costs The costs
 * @returns The indices of the costs that no other cost dominates, in increasing order
 */
std::vector<std::size_t> paretoElemThreadsCosts(const std::vector<ElemThreadsCost> & costs);

/**
 * Partition of a team by element or side. The element threads of an element or side are the
 * threads of the team that assemble it. A team assembles several elements or sides, so that short
 * quadrature point loops keep its threads busy. The number of element threads is a launch
 * parameter, see TeamLaunch::elem_threads. A dispatch can split its elements or sides into blocks,
 * such as one per variable component, each covered by its own teams. The block of a team is then
 * uniform across the team.
 */
class ElemThreads
{
public:
  /**
   * Constructor
   * @param team The team handle
   * @param size The number of element threads, at most the team size. The constructor clamps it
   * to [1, team size], which gives the compiler its range. Without the range, ptxas allocates more
   * registers for the index arithmetic of the element threads.
   * @param n_items The number of elements or sides of the block of the team
   * @param group The index of the group of elements or sides of the team within its block
   */
  template <typename Team>
  KOKKOS_FUNCTION ElemThreads(const Team & team,
                              const unsigned int size,
                              const ThreadID n_items,
                              const ThreadID group)
    : _size(::Kokkos::max(1u, ::Kokkos::min(size, static_cast<unsigned int>(team.team_size())))),
      _count(team.team_size() / _size),
      _index(team.team_rank() / _size),
      _rank(team.team_rank() % _size),
      _item(group * _count + _index),
      _active(_item < n_items)
  {
    // A thread without an element or side still reaches the team barriers, and reads a valid one
    if (!_active)
      _item = n_items - 1;
  }

  /**
   * Get the index of the element or side within the block of the team
   */
  KOKKOS_FUNCTION ThreadID item() const { return _item; }
  /**
   * Get whether the element threads assemble their element or side
   */
  KOKKOS_FUNCTION bool active() const { return _active; }
  /**
   * Get the number of elements or sides of the team
   */
  KOKKOS_FUNCTION unsigned int count() const { return _count; }
  /**
   * Get the index of the element or side within the team
   */
  KOKKOS_FUNCTION unsigned int index() const { return _index; }
  /**
   * Get the rank of the thread within the element threads
   */
  KOKKOS_FUNCTION unsigned int rank() const { return _rank; }
  /**
   * Get the number of element threads
   */
  KOKKOS_FUNCTION unsigned int size() const { return _size; }

private:
  /// Number of element threads
  const unsigned int _size;
  /// Number of elements or sides per team
  const unsigned int _count;
  /// Index of the element or side within the team
  const unsigned int _index;
  /// Rank of the thread within the element threads
  const unsigned int _rank;
  /// Index of the element or side within the block of the team
  ThreadID _item;
  /// Whether the element threads assemble their element or side
  const bool _active;
};

/**
 * Base class for Kokkos functor dispatcher.
 * Used for type erasure so that the base class of functors can hold the dispatcher without knowing
 * the actual type of functors.
 */
class DispatcherBase
{
public:
  virtual ~DispatcherBase() {}
  /**
   * Dispatch this functor with Kokkos parallel_for() given a Kokkos execution policy
   * @param policy The Kokkos execution policy
   */
  virtual void parallelFor(const Policy & /* policy */)
  {
    mooseError("parallelFor() called for an instance that is not a dispatcher.");
  }
  /**
   * Dispatch this functor with Kokkos parallel_reduce() given a Kokkos execution policy and result
   * buffer
   * @param policy The Kokkos execution policy
   * @param result The result buffer
   */
  virtual void parallelReduce(const Policy & /* policy */,
                              ::Kokkos::View<Real *, ::Kokkos::HostSpace> & /* result */)
  {
    mooseError("parallelReduce() called for an instance that is not a reducer.");
  }
  /**
   * Enqueue a team dispatch of this functor without waiting for its completion
   * @param launch The team launch
   */
  virtual void parallelForTeams(const TeamLaunch & /* launch */)
  {
    mooseError("parallelForTeams() called for an instance that is not a team dispatcher.");
  }
  /**
   * Get the largest team size with which this functor can be dispatched
   * @param launch The team launch, whose scratch size limits the team size
   */
  virtual unsigned int teamSizeMax(const TeamLaunch & /* launch */) const
  {
    mooseError("teamSizeMax() called for an instance that is not a team dispatcher.");
  }
  /**
   * Get the number of teams of a launch that one streaming multiprocessor or compute unit holds at
   * once. A host backend gives one.
   * @param launch The team launch
   */
  virtual unsigned int residentTeams(const TeamLaunch & /* launch */) const
  {
    mooseError("residentTeams() called for an instance that is not a team dispatcher.");
  }
  /**
   * Get the launch tuner of a shape of the team operation of this dispatcher
   * @param shape The dispatch inputs
   */
  virtual TeamLaunchTuner & teamLaunchTuner(const TeamLaunchShape & /* shape */)
  {
    mooseError("teamLaunchTuner() called for an instance that is not a team dispatcher.");
  }
};

/**
 * Class that dispatches a parallel loop operation of a Kokkos functor.
 * Calls operator() of the functor with a specified function tag.
 * @tparam Operation The function tag of operator() to be dispatched
 * @tparam Object The functor class type
 */
template <typename Operation, typename Object>
class Dispatcher : public DispatcherBase
{
public:
  /**
   * Constructor
   * @param object The pointer to the functor. This dispatcher is constructed by the base class of
   * functors, and the actual type of functors is unknown by the base class. Therefore, it is passed
   * as a void pointer and cast to the actual type here.
   */
  Dispatcher(const void * object)
    : _functor_host(*static_cast<const Object *>(object)), _functor_device(_functor_host)
  {
  }
  /**
   * Copy constructor for parallel dispatch
   */
  Dispatcher(const Dispatcher & functor)
    : _functor_host(functor._functor_host),
      _functor_device(functor._functor_host),
      _begin(functor._begin),
      _end(functor._end),
      _stride(functor._stride)
  {
  }

  void parallelFor(const Policy & policy) override final;

  /**
   * The parallel computation entry function called by Kokkos::parallel_for. Each thread processes
   * the items at a stride of the thread count of the launch.
   */
  KOKKOS_FUNCTION void operator()(const ThreadID tid) const
  {
    for (ThreadID item = _begin + tid; item < _end; item += _stride)
      _functor_device(Operation{}, item, _functor_device);
  }

private:
  /**
   * Build the candidate launches of a dispatch over a number of items
   */
  std::vector<RangeLaunch> rangeLaunches(ThreadID n_items) const;

  /**
   * Reference of the functor on host
   */
  const Object & _functor_host;
  /**
   * Copy of the functor on device
   */
  const Object _functor_device;
  /// Range of the items of the current dispatch
  ThreadID _begin = 0;
  ThreadID _end = 0;
  /// Number of threads of the current dispatch
  ThreadID _stride = 1;
  /// Launch tuners per item count. The copies of this dispatcher for a launch leave them empty.
  std::map<ThreadID, RangeLaunchTuner> _tuners;
};

template <typename Operation, typename Object>
void
Dispatcher<Operation, Object>::parallelFor(const Policy & policy)
{
  const ThreadID n_items = policy.end() - policy.begin();
  if (!n_items)
    return;

  auto & tuner = _tuners[n_items];
  if (tuner.empty())
    tuner.setCandidates(rangeLaunches(n_items));

  tuner.run(
      [&](const RangeLaunch & launch)
      {
        _begin = policy.begin();
        _end = policy.end();
        _stride = launch.threads;
        ::Kokkos::parallel_for(Policy(0, launch.threads), *this);
      });
}

template <typename Operation, typename Object>
std::vector<RangeLaunch>
Dispatcher<Operation, Object>::rangeLaunches(const ThreadID n_items) const
{
  // The uncapped launch, one thread per item
  std::vector<RangeLaunch> launches{{n_items}};

#if defined(MOOSE_ENABLE_KOKKOS_GPU) && defined(KOKKOS_ENABLE_CUDA)
  // The kernel and the block size that Kokkos launches for this dispatcher. A range launch has no
  // dynamic shared memory.
  using Closure = ::Kokkos::Impl::ParallelFor<Dispatcher, Policy>;
  using Launch = ::Kokkos::Impl::CudaParallelLaunch<Closure, typename Policy::launch_bounds>;
  const ::Kokkos::Cuda space;
  const auto instance = space.impl_internal_space_instance();
  const auto attributes = Launch::get_cuda_func_attributes(instance);
  const int block = ::Kokkos::Impl::cuda_get_opt_block_size<Dispatcher,
                                                            typename Policy::launch_bounds>(
      instance, attributes, *this, 1, 0, 0);

  // KOKKOS_IMPL_CUDA_SAFE_CALL names Kokkos unqualified, which resolves to Moose::Kokkos here
  int resident = 0;
  ::Kokkos::Impl::cuda_internal_safe_call(
      cudaOccupancyMaxActiveBlocksPerMultiprocessor(
          &resident, Launch::get_kernel_func(), block, 0),
      "cudaOccupancyMaxActiveBlocksPerMultiprocessor",
      __FILE__,
      __LINE__);

  // The block scheduler places a grid of b CUDA blocks per streaming multiprocessor as b resident
  // blocks on each one. Fewer resident blocks give each warp a larger share of the L1 cache. A
  // kernel without shared memory cannot get this from the carveout hint, because the driver
  // ignores the hint for it. Each block count below the resident blocks of the uncapped launch is a
  // candidate when its grid is smaller than the uncapped one.
  const std::size_t wave = std::size_t(space.cuda_device_prop().multiProcessorCount) * block;
  for (const auto blocks : make_range(1, resident))
    if (blocks * wave < n_items)
      launches.push_back({static_cast<ThreadID>(blocks * wave)});
#endif

  return launches;
}

/**
 * Dispatcher of a team operation of a functor. Each team calls
 * operator()(Operation, const TeamMember<Operation> &, const Object &) of the functor.
 * @tparam Operation The function tag of the team operator()
 * @tparam Object The functor class type
 */
template <typename Operation, typename Object>
class TeamDispatcher : public DispatcherBase
{
public:
  /**
   * Constructor
   * @param object The pointer to the functor, passed as a void pointer for the same reason as in
   * Dispatcher
   */
  TeamDispatcher(const void * object)
    : _functor_host(*static_cast<const Object *>(object)), _functor_device(_functor_host)
  {
  }
  /**
   * Copy constructor for parallel dispatch, which copies the functor from its host reference
   */
  TeamDispatcher(const TeamDispatcher & functor)
    : _functor_host(functor._functor_host), _functor_device(functor._functor_host)
  {
  }

  void parallelForTeams(const TeamLaunch & launch) override final
  {
    ::Kokkos::parallel_for(policy(launch), *this);
  }

  unsigned int teamSizeMax(const TeamLaunch & launch) const override final;

  unsigned int residentTeams(const TeamLaunch & launch) const override final;

  TeamLaunchTuner & teamLaunchTuner(const TeamLaunchShape & shape) override final
  {
    return _tuners[shape];
  }

  KOKKOS_FUNCTION void operator()(const Operation & operation,
                                  const TeamMember<Operation> & team) const
  {
    _functor_device(operation, team, _functor_device);
  }

private:
  /**
   * Build the team policy of a launch
   */
  static TeamPolicy<Operation> policy(const TeamLaunch & launch);

  /**
   * Reference of the functor on host
   */
  const Object & _functor_host;
  /**
   * Copy of the functor on device
   */
  const Object _functor_device;
  /// Launch tuners of the shapes of the team operation. The copies of this dispatcher for a launch
  /// leave them empty.
  std::map<TeamLaunchShape, TeamLaunchTuner> _tuners;
};

template <typename Operation, typename Object>
unsigned int
TeamDispatcher<Operation, Object>::teamSizeMax(const TeamLaunch & launch) const
{
  // A host backend rejects a policy whose team size exceeds its maximum, so the query policy
  // leaves the team size to the backend
  auto query = launch;
  query.team_size = 0;

  return policy(query).team_size_max(*this, ::Kokkos::ParallelForTag());
}

template <typename Operation, typename Object>
unsigned int
TeamDispatcher<Operation, Object>::residentTeams([[maybe_unused]] const TeamLaunch & launch) const
{
#if defined(MOOSE_ENABLE_KOKKOS_GPU) && defined(KOKKOS_ENABLE_CUDA)
  // The kernel that Kokkos launches for this dispatcher and its policy
  using Closure = ::Kokkos::Impl::ParallelFor<TeamDispatcher, TeamPolicy<Operation>>;
  using Launch = ::Kokkos::Impl::
      CudaParallelLaunch<Closure, typename TeamPolicy<Operation>::traits::launch_bounds>;
  const auto kernel = Launch::get_kernel_func();

  // Kokkos adds the team reduction space of (team_size + 2) reals to the scratch
  const int shmem = launch.scratch_bytes + sizeof(double) * (launch.team_size + 2);

  // The occupancy query counts no CUDA block above the opted-in dynamic shared memory size.
  // Kokkos opts in to the size of a launch at the launch, so the query does the same.
  // KOKKOS_IMPL_CUDA_SAFE_CALL names Kokkos unqualified, which resolves to Moose::Kokkos here
  auto check = [](const cudaError_t error, const char * call)
  { ::Kokkos::Impl::cuda_internal_safe_call(error, call, __FILE__, __LINE__); };

  cudaFuncAttributes attributes;
  check(cudaFuncGetAttributes(&attributes, kernel), "cudaFuncGetAttributes");
  if (shmem > attributes.maxDynamicSharedSizeBytes)
    check(cudaFuncSetAttribute(kernel, cudaFuncAttributeMaxDynamicSharedMemorySize, shmem),
          "cudaFuncSetAttribute");

  int blocks = 0;
  check(cudaOccupancyMaxActiveBlocksPerMultiprocessor(&blocks, kernel, launch.team_size, shmem),
        "cudaOccupancyMaxActiveBlocksPerMultiprocessor");
  return blocks;
#else
  return 1;
#endif
}

template <typename Operation, typename Object>
TeamPolicy<Operation>
TeamDispatcher<Operation, Object>::policy(const TeamLaunch & launch)
{
  auto policy = launch.team_size ? TeamPolicy<Operation>(launch.league_size, launch.team_size)
                                 : TeamPolicy<Operation>(launch.league_size, ::Kokkos::AUTO);

  if (launch.scratch_bytes)
    policy.set_scratch_size(0, ::Kokkos::PerTeam(launch.scratch_bytes));

  return policy;
}

/**
 * Class that dispatches a parallel reduction operation of a Kokkos functor.
 * Calls operator() of the functor with a specified function tag.
 * @tparam Operation The function tag of operator() to be dispatched
 * @tparam Object The functor class type
 */
template <typename Operation, typename Object>
class Reducer : public DispatcherBase
{
public:
  /**
   * Constructor
   * @param object The pointer to the functor. This reducer is constructed by the base class of
   * functors, and the actual type of functors is unknown by the base class. Therefore, it is passed
   * as a void pointer and cast to the actual type here.
   */
  Reducer(const void * object)
    : _functor_host(*static_cast<const Object *>(object)), _functor_device(_functor_host)
  {
  }
  /**
   * Copy constructor for parallel dispatch
   */
  Reducer(const Reducer & functor)
    : value_count(functor.value_count),
      _functor_host(functor._functor_host),
      _functor_device(functor._functor_host)
  {
  }

  void parallelReduce(const Policy & policy,
                      ::Kokkos::View<Real *, ::Kokkos::HostSpace> & result) override final
  {
    value_count = result.size();

    ::Kokkos::parallel_reduce(policy, *this, result);
    ::Kokkos::fence();
  }

  using value_type = Real[];
  using size_type = ::Kokkos::View<Real *>::size_type;

  size_type value_count;

  /**
   * The parallel computation entry function called by Kokkos::parallel_reduce
   */
  KOKKOS_FUNCTION void operator()(const ThreadID tid, value_type result) const
  {
    _functor_device(Operation{}, tid, _functor_device, result);
  }

  /**
   * Functions required by the reducer concept of Kokkos
   */
  ///@{
  KOKKOS_FUNCTION void join(value_type result, const value_type source) const
  {
    _functor_device.template join<Object>(result, source);
  }
  KOKKOS_FUNCTION void init(value_type result) const
  {
    _functor_device.template init<Object>(result);
  }
  ///@}

private:
  /**
   * Reference of the functor on host
   */
  const Object & _functor_host;
  /**
   * Copy of the functor on device
   */
  const Object _functor_device;
};

/**
 * Base class for dispatcher registry entry.
 * Used for type erasure so that the registry can hold dispatchers for different functor types in a
 * single container.
 */
class DispatcherRegistryEntryBase
{
public:
  virtual ~DispatcherRegistryEntryBase() {}

  /**
   * Build a dispatcher for this operation and functor
   * @param object The pointer to the functor
   */
  virtual std::unique_ptr<DispatcherBase> build(const void * object) const = 0;

  /**
   * Set whether the user has overriden the hook method associated with this operation
   * @param flag Whether the user has overriden the hook method
   */
  void hasUserMethod(bool flag) { _has_user_method = flag; }
  /**
   * Get whether the user has overriden the hook method associated with this operation
   * @returns Whether the user has overriden the hook method
   */
  bool hasUserMethod() const { return _has_user_method; }

private:
  /**
   * Flag whether the user has overriden the hook method associated with this operation
   */
  bool _has_user_method = false;
};

/**
 * Class that stores the information of a dispatcher and builds it.
 * This shell class is the entry of the dispatcher registry instead of the dispatcher itself.
 * The reason this class does not dispatch the functor directly is to let the dispatcher hold
 * the reference of the functor so that the functor does not need to be copied twice at each
 * dispatch. Namely, dispatchers are to be built and held by the functors, not the registry.
 * @tparam Operation The function tag of operator() to be dispatched
 * @tparam Object The functor class type
 */
///@{
template <typename Operation, typename Object>
class DispatcherRegistryEntry : public DispatcherRegistryEntryBase
{
public:
  std::unique_ptr<DispatcherBase> build(const void * object) const override final
  {
    return std::make_unique<Dispatcher<Operation, Object>>(object);
  }
};

template <typename Operation, typename Object>
class TeamDispatcherRegistryEntry : public DispatcherRegistryEntryBase
{
public:
  std::unique_ptr<DispatcherBase> build(const void * object) const override final
  {
    return std::make_unique<TeamDispatcher<Operation, Object>>(object);
  }
};

template <typename Operation, typename Object>
class ReducerRegistryEntry : public DispatcherRegistryEntryBase
{
public:
  std::unique_ptr<DispatcherBase> build(const void * object) const override final
  {
    return std::make_unique<Reducer<Operation, Object>>(object);
  }
};
///@}

/**
 * Class that registers dispatchers of all Kokkos functors
 */
class DispatcherRegistry
{
public:
  DispatcherRegistry() = default;

  DispatcherRegistry(DispatcherRegistry const &) = delete;
  DispatcherRegistry & operator=(DispatcherRegistry const &) = delete;

  DispatcherRegistry(DispatcherRegistry &&) = delete;
  DispatcherRegistry & operator=(DispatcherRegistry &&) = delete;

  /**
   * Register a dispatcher of an operation of a functor
   * @tparam Operation The function tag of operator() to be dispatched
   * @tparam Object The functor class type
   * @param name The registered object type name
   */
  template <typename Operation, typename Object>
  static void addDispatcher(const std::string & name)
  {
    auto operation = std::type_index(typeid(Operation));

    getRegistry()._dispatchers[std::make_pair(operation, name)] =
        std::make_unique<DispatcherRegistryEntry<Operation, Object>>();
  }

  /**
   * Register a team dispatcher of a team operation of a functor
   * @tparam Operation The function tag of the team operator() to be dispatched
   * @tparam Object The functor class type
   * @param name The registered object type name
   */
  template <typename Operation, typename Object>
  static void addTeamDispatcher(const std::string & name)
  {
    auto operation = std::type_index(typeid(Operation));
    getRegistry()._dispatchers[std::make_pair(operation, name)] =
        std::make_unique<TeamDispatcherRegistryEntry<Operation, Object>>();
  }

  /**
   * Register a reducer of an operation of a functor
   * @tparam Operation The function tag of operator() to be dispatched
   * @tparam Object The functor class type
   * @param name The registered object type name
   */
  template <typename Operation, typename Object>
  static void addReducer(const std::string & name)
  {
    auto operation = std::type_index(typeid(Operation));

    getRegistry()._dispatchers[std::make_pair(operation, name)] =
        std::make_unique<ReducerRegistryEntry<Operation, Object>>();
  }

  /**
   * Register the dispatchers of a loop of a functor on the reference and on the current
   * configuration
   * @tparam Loop The function tag of the loop
   * @tparam Object The functor class type
   * @param name The registered object type name
   */
  template <typename Loop, typename Object>
  static void addDeformationDispatcher(const std::string & name);

  /**
   * Register the reducers of a loop of a functor on the reference and on the current configuration
   * @tparam Loop The function tag of the loop
   * @tparam Object The functor class type
   * @param name The registered object type name
   */
  template <typename Loop, typename Object>
  static void addDeformationReducer(const std::string & name);

  /**
   * Set whether the user has overriden the hook method associated with an operation of a functor
   * @tparam Operation The function tag of operator()
   * @param name The registered object type name
   * @param flag Whether the user has overriden the hook method
   */
  template <typename Operation>
  static void hasUserMethod(const std::string & name, const bool flag)
  {
    getDispatcher<Operation>(name)->hasUserMethod(flag);
  }
  /**
   * Set whether the user has overriden the hook method associated with a loop of a functor on both
   * configurations
   * @tparam Loop The function tag of the loop
   * @param name The registered object type name
   * @param flag Whether the user has overriden the hook method
   */
  template <typename Loop>
  static void hasDeformationUserMethod(const std::string & name, const bool flag);

  /**
   * Get whether the user has overriden the hook method associated with an operation of a functor
   * @tparam Operation The function tag of operator()
   * @param name The registered object type name
   * @returns Whether the user has overriden the hook method
   */
  template <typename Operation>
  static bool hasUserMethod(const std::string & name)
  {
    return getDispatcher<Operation>(name)->hasUserMethod();
  }
  /**
   * Get whether the user has overriden the hook method associated with a loop of a functor
   * @tparam Loop The function tag of the loop
   * @param name The registered object type name
   * @returns Whether the user has overriden the hook method
   */
  template <typename Loop>
  static bool hasDeformationUserMethod(const std::string & name)
  {
    return hasUserMethod<DeformationLoop<Loop, false>>(name);
  }

  /**
   * Record a compile-time property of a registered object type
   * @param property The property name
   * @param name The registered object type name
   * @param value The property value
   */
  static void
  setProperty(const std::string & property, const std::string & name, unsigned int value)
  {
    getRegistry()._properties[std::make_pair(property, name)] = value;
  }

  /**
   * Get a compile-time property of a registered object type
   * @param property The property name
   * @param name The registered object type name
   * @returns The property value
   */
  static unsigned int getProperty(const std::string & property, const std::string & name);

  /**
   * Build and get a dispatcher of an operation of a functor
   * @tparam Operation The function tag of operator()
   * @param object The pointer to the functor
   * @param name The registered object type name
   * @returns The dispatcher
   */
  template <typename Operation>
  static std::unique_ptr<DispatcherBase> build(const void * object, const std::string & name)
  {
    return getDispatcher<Operation>(name)->build(object);
  }
  /**
   * Build and get the dispatcher of a loop of a functor compiled for its deformation
   * @tparam Loop The function tag of the loop
   * @param object The pointer to the functor
   * @param name The registered object type name
   * @param displaced Whether the functor is posed on the current configuration
   * @returns The dispatcher
   */
  template <typename Loop>
  static std::unique_ptr<DispatcherBase>
  buildDeformation(const void * object, const std::string & name, const bool displaced)
  {
    return displaced ? build<DeformationLoop<Loop, true>>(object, name)
                     : build<DeformationLoop<Loop, false>>(object, name);
  }

private:
  /**
   * Get the registry singleton
   * @returns The registry singleton
   */
  static DispatcherRegistry & getRegistry();

  /**
   * Get the dispatcher shell of an operation of a functor
   * @tparam Operation The function tag of operator()
   * @param name The registered object type name
   * @returns The dispatcher shell
   */
  template <typename Operation>
  static auto & getDispatcher(const std::string & name)
  {
    auto operation = std::type_index(typeid(Operation));

    auto it = getRegistry()._dispatchers.find(std::make_pair(operation, name));
    if (it == getRegistry()._dispatchers.end())
      mooseError("Kokkos functor dispatcher not registered for object type '",
                 name,
                 "'. Double check that you used Kokkos-specific registration macro.");

    return it->second;
  }

  /**
   * Map containing the dispatcher shells with the key being the pair of function tag type index and
   * registered object type name
   */
  std::map<std::pair<std::type_index, std::string>, std::unique_ptr<DispatcherRegistryEntryBase>>
      _dispatchers;
  /**
   * Compile-time properties of registered object types, keyed by property and object type name
   */
  std::map<std::pair<std::string, std::string>, unsigned int> _properties;
};

template <typename Loop, typename Object>
void
DispatcherRegistry::addDeformationDispatcher(const std::string & name)
{
  addDispatcher<DeformationLoop<Loop, false>, Object>(name);
  addDispatcher<DeformationLoop<Loop, true>, Object>(name);
}

template <typename Loop, typename Object>
void
DispatcherRegistry::addDeformationReducer(const std::string & name)
{
  addReducer<DeformationLoop<Loop, false>, Object>(name);
  addReducer<DeformationLoop<Loop, true>, Object>(name);
}

template <typename Loop>
void
DispatcherRegistry::hasDeformationUserMethod(const std::string & name, const bool flag)
{
  hasUserMethod<DeformationLoop<Loop, false>>(name, flag);
  hasUserMethod<DeformationLoop<Loop, true>>(name, flag);
}

template <typename T, typename = void>
struct has_split_linear_fv_flux_dispatchers : std::false_type
{
};

template <typename T>
struct has_split_linear_fv_flux_dispatchers<T,
                                            std::void_t<typename T::InternalRightHandSideLoop,
                                                        typename T::BoundaryRightHandSideLoop,
                                                        typename T::InternalMatrixLoop,
                                                        typename T::BoundaryMatrixLoop>>
  : std::true_type
{
};

template <typename Object>
bool
hasLinearFVMatrixContribution()
{
  return &Object::template computeMatrixContribution<Object> !=
             Object::template defaultMatrixContribution<Object>() ||
         &Object::template computeNeighborMatrixContribution<Object> !=
             Object::template defaultNeighborMatrixContribution<Object>();
}

template <typename Object>
bool
hasInternalLinearFVFluxMatrixContribution()
{
  return &Object::template computeInternalMatrixContribution<Object> !=
             Object::template defaultInternalMatrixContribution<Object>() ||
         &Object::template computeInternalNeighborMatrixContribution<Object> !=
             Object::template defaultInternalNeighborMatrixContribution<Object>();
}

template <typename Object>
bool
hasBoundaryLinearFVFluxMatrixContribution()
{
  return &Object::template computeBoundaryMatrixContribution<Object> !=
         Object::template defaultBoundaryMatrixContribution<Object>();
}

template <typename Object>
void
registerLinearFVKernelDispatchers(const std::string & objectname)
{
  if constexpr (has_split_linear_fv_flux_dispatchers<Object>::value)
  {
    DispatcherRegistry::addDispatcher<typename Object::InternalRightHandSideLoop, Object>(
        objectname);
    DispatcherRegistry::addDispatcher<typename Object::BoundaryRightHandSideLoop, Object>(
        objectname);
    DispatcherRegistry::addDispatcher<typename Object::InternalMatrixLoop, Object>(objectname);
    DispatcherRegistry::addDispatcher<typename Object::BoundaryMatrixLoop, Object>(objectname);

    DispatcherRegistry::hasUserMethod<typename Object::InternalMatrixLoop>(
        objectname, hasInternalLinearFVFluxMatrixContribution<Object>());
    DispatcherRegistry::hasUserMethod<typename Object::BoundaryMatrixLoop>(
        objectname, hasBoundaryLinearFVFluxMatrixContribution<Object>());
  }
  else
  {
    DispatcherRegistry::addDispatcher<typename Object::RightHandSideLoop, Object>(objectname);
    DispatcherRegistry::addDispatcher<typename Object::MatrixLoop, Object>(objectname);

    DispatcherRegistry::hasUserMethod<typename Object::MatrixLoop>(
        objectname, hasLinearFVMatrixContribution<Object>());
  }
}

} // namespace Moose::Kokkos

// Kernel, NodalKernel, BC

namespace Moose::Kokkos
{

/**
 * Register the team dispatchers of a loop of a precompute object on the reference and on the
 * current configuration
 * @tparam Loop The function tag of the loop
 * @tparam Object The functor class type
 * @param objectname The registered object type name
 * @param family The hook family that the loop assembles
 * @param has_user_method Whether the object defines the hooks that the loop assembles
 * @param stored_size The number of reals that the loop stores per quadrature point and trial
 * function, see precompute_stored_size
 */
template <typename Loop, typename Object>
void
registerPrecomputeDispatchers(const std::string & objectname,
                              const PrecomputeFamily family,
                              const bool has_user_method,
                              const unsigned int stored_size)
{
  using Reference = DeformationLoop<Loop, false>;
  using Displaced = DeformationLoop<Loop, true>;

  DispatcherRegistry::addTeamDispatcher<Reference, Object>(objectname);
  DispatcherRegistry::addTeamDispatcher<Displaced, Object>(objectname);
  DispatcherRegistry::hasUserMethod<Reference>(objectname, has_user_method);
  DispatcherRegistry::hasUserMethod<Displaced>(objectname, has_user_method);
  DispatcherRegistry::setProperty(precomputeStoredSizeProperty(family), objectname, stored_size);
}

template <typename Object>
void
registerResidualObjectDispatchers(const std::string & objectname)
{
  using namespace Moose::Kokkos;

  if constexpr (Object::uses_precompute_hooks)
  {
    static_assert(has_residual_hook<Object>,
                  "A Kokkos kernel or integrated BC must define at least one of "
                  "precomputeQpResidualValue(), precomputeQpResidualGrad(), or "
                  "precomputeQpResidualCurl() with the signature documented in "
                  "KokkosPrecomputeHookTraits.h.");

    constexpr bool is_vector = Object::uses_vector_test_functions;
    using Family = PrecomputeFamily;

    registerPrecomputeDispatchers<typename Object::ResidualLoop, Object>(
        objectname,
        Family::Residual,
        true,
        precompute_stored_size<is_vector, Family::Residual, Object>);
    registerPrecomputeDispatchers<typename Object::JacobianLoop, Object>(
        objectname,
        Family::Jacobian,
        has_jacobian_hook<Object>,
        precompute_stored_size<is_vector, Family::Jacobian, Object>);
    registerPrecomputeDispatchers<typename Object::OffDiagJacobianLoop, Object>(
        objectname,
        Family::OffDiagJacobian,
        has_offdiag_jacobian_hook<Object>,
        precompute_stored_size<is_vector, Family::OffDiagJacobian, Object>);

    if constexpr (Object::supports_scalar_jacobian)
      registerPrecomputeDispatchers<typename Object::OffDiagJacobianScalarLoop, Object>(
          objectname,
          Family::OffDiagJacobianScalar,
          has_offdiag_jacobian_scalar_hook<Object>,
          precompute_stored_size<is_vector, Family::OffDiagJacobianScalar, Object>);

    constexprFor<Object::max_displacement_tile>(
        [&](auto t)
        {
          DispatcherRegistry::addTeamDispatcher<
              typename Object::template DisplacementJacobianLoop<decltype(t)::value + 1>,
              Object>(objectname);
        });
  }
  else
  {
    DispatcherRegistry::addDeformationDispatcher<typename Object::ResidualLoop, Object>(
        objectname);
    DispatcherRegistry::addDeformationDispatcher<typename Object::JacobianLoop, Object>(
        objectname);
    DispatcherRegistry::addDeformationDispatcher<typename Object::OffDiagJacobianLoop, Object>(
        objectname);
    DispatcherRegistry::hasDeformationUserMethod<typename Object::JacobianLoop>(
        objectname,
        &Object::template computeQpJacobian<Object> != Object::template defaultJacobian<Object>());
    DispatcherRegistry::hasDeformationUserMethod<typename Object::OffDiagJacobianLoop>(
        objectname,
        &Object::template computeQpOffDiagJacobian<Object> !=
            Object::template defaultOffDiagJacobian<Object>());
  }
}

} // namespace Moose::Kokkos

#define callRegisterKokkosResidualObjectFunction(classname, objectname)                            \
  static char registerKokkosResidualObject##classname()                                            \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    registerResidualObjectDispatchers<classname>(objectname);                                      \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_residual_object_##classname,         \
                                            __COUNTER__) =                                         \
      registerKokkosResidualObject##classname()

#define registerKokkosResidualObject(app, classname)                                               \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosResidualObjectFunction(classname, #classname)

#define registerKokkosResidualObjectAliased(app, classname, alias)                                 \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosResidualObjectFunction(classname, alias)

// AD Kernel, NodalKernel, BC

namespace Moose::Kokkos
{

/**
 * Whether a residual object declares the number of derivative slots of its pointwise AD residual
 */
///@{
template <typename Object, typename = void>
struct HasMaxADSlots : std::false_type
{
};
template <typename Object>
struct HasMaxADSlots<Object, std::void_t<decltype(Object::max_ad_slots)>> : std::true_type
{
};
///@}

/**
 * Number of dual slots of the displaced instantiation of a pointwise AD object. It is the optional
 * max_ad_displaced_slots of the object. The default leaves room for the quadrature point position.
 */
///@{
template <typename Object, typename = void>
struct ADDisplacedSlots
{
  static constexpr unsigned int value = Object::max_ad_slots + AD_POSITION_SLOTS;
};
template <typename Object>
struct ADDisplacedSlots<Object, std::void_t<decltype(Object::max_ad_displaced_slots)>>
{
  static constexpr unsigned int value = Object::max_ad_displaced_slots;
};
template <typename Object>
inline constexpr unsigned int ad_displaced_slots = ADDisplacedSlots<Object>::value;
///@}

/**
 * Register the team dispatchers of a loop of an AD object on the reference and on the current
 * configuration
 * @tparam Loop The function tag of the loop
 * @tparam Object The functor class type
 * @param objectname The registered object type name
 */
template <typename Loop, typename Object>
void
registerDeformationTeamDispatchers(const std::string & objectname)
{
  DispatcherRegistry::addTeamDispatcher<DeformationLoop<Loop, false>, Object>(objectname);
  DispatcherRegistry::addTeamDispatcher<DeformationLoop<Loop, true>, Object>(objectname);
}

/**
 * Register the dispatchers of a pointwise AD residual object and record its max_ad_slots and
 * max_ad_displaced_slots. A team object gets a residual dispatcher without slots, a residual and
 * Jacobian dispatcher with the slots, and one with the displacement slots.
 * @tparam Object The residual object type
 * @param objectname The registered object name
 */
template <typename Object>
void
registerADResidualObjectDispatchers(const std::string & objectname)
{
  static_assert(HasMaxADSlots<Object>::value,
                "A Kokkos AD residual object must declare 'static constexpr unsigned int "
                "max_ad_slots', the number of derivative directions its residual reads: one for "
                "each coupled value and three for each coupled gradient.");

  // Team AD objects compile the residual alone without slots, and the residual and Jacobian with
  // and without the displacement slots, which they dispatch when a displacement component is
  // seeded. Each loop is compiled once per configuration.
  if constexpr (Object::uses_team_dispatch)
  {
    registerDeformationTeamDispatchers<typename Object::ResidualLoop, Object>(objectname);
    registerDeformationTeamDispatchers<typename Object::ResidualAndJacobianLoop, Object>(
        objectname);
    registerDeformationTeamDispatchers<typename Object::DisplacementSeededLoop, Object>(
        objectname);
  }
  else
    DispatcherRegistry::addDeformationDispatcher<typename Object::ResidualLoop, Object>(
        objectname);

  DispatcherRegistry::setProperty("max_ad_slots", objectname, Object::max_ad_slots);
  DispatcherRegistry::setProperty(
      "max_ad_displaced_slots", objectname, ad_displaced_slots<Object>);
}

/**
 * Register the dispatchers of a material on the reference and on the current configuration. A
 * material computing pointwise AD properties evaluates them with or without the displacement
 * derivatives, which its slots decide, so it gets one property loop per (chained, displaced) pair.
 * @tparam Object The material type
 * @param objectname The registered object name
 */
template <typename Object>
void
registerMaterialDispatchers(const std::string & objectname)
{
  const bool has_init = &Object::template initQpStatefulProperties<Object> !=
                        Object::template defaultInitStateful<Object>();

  auto add_init = [&](auto init)
  {
    using Init = decltype(init);
    DispatcherRegistry::addDeformationDispatcher<Init, Object>(objectname);
    DispatcherRegistry::hasDeformationUserMethod<Init>(objectname, has_init);
  };
  add_init(typename Object::ElementInit{});
  add_init(typename Object::SideInit{});
  add_init(typename Object::NeighborInit{});

  auto add_compute = [&](auto compute)
  {
    using Compute = decltype(compute);
    if constexpr (Object::uses_ad_properties)
    {
      using Unchained = typename Object::template ADComputeLoop<Compute, false>;
      using Chained = typename Object::template ADComputeLoop<Compute, true>;
      DispatcherRegistry::addDeformationDispatcher<Unchained, Object>(objectname);
      DispatcherRegistry::addDeformationDispatcher<Chained, Object>(objectname);
    }
    else
      DispatcherRegistry::addDeformationDispatcher<Compute, Object>(objectname);
  };
  add_compute(typename Object::ElementCompute{});
  add_compute(typename Object::SideCompute{});
  add_compute(typename Object::NeighborCompute{});
}

} // namespace Moose::Kokkos

#define callRegisterKokkosADResidualObjectFunction(classname, objectname)                          \
  static char registerKokkosADResidualObject##classname()                                          \
  {                                                                                                \
    Moose::Kokkos::registerADResidualObjectDispatchers<classname>(objectname);                     \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_ad_residual_object_##classname,      \
                                            __COUNTER__) =                                         \
      registerKokkosADResidualObject##classname()

#define registerKokkosADResidualObject(app, classname)                                             \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosADResidualObjectFunction(classname, #classname)

#define registerKokkosADResidualObjectAliased(app, classname, alias)                               \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosADResidualObjectFunction(classname, alias)

#define callRegisterKokkosLinearFVKernelFunction(classname, objectname)                            \
  static char registerKokkosLinearFVKernel##classname()                                            \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    registerLinearFVKernelDispatchers<classname>(objectname);                                      \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  static char combineNames(kokkos_dispatcher_linear_fv_kernel_##classname, __COUNTER__) =          \
      registerKokkosLinearFVKernel##classname()

#define registerKokkosLinearFVKernel(app, classname)                                               \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosLinearFVKernelFunction(classname, #classname)

#define registerKokkosLinearFVKernelAliased(app, classname, alias)                                 \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosLinearFVKernelFunction(classname, alias)

#define callRegisterKokkosLinearFVBoundaryConditionFunction(classname, objectname)                 \
  static char registerKokkosLinearFVBoundaryCondition##classname()                                 \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    DispatcherRegistry::addDispatcher<classname::BoundaryValueLoop, classname>(objectname);        \
    DispatcherRegistry::addDispatcher<classname::BoundaryNormalGradientLoop, classname>(           \
                                                                                                   \
        objectname);                                                                               \
    DispatcherRegistry::hasUserMethod<classname::BoundaryValueLoop>(                               \
        objectname,                                                                                \
        &classname::computeBoundaryValue<classname> !=                                             \
            classname::defaultBoundaryValue<classname>());                                         \
    DispatcherRegistry::hasUserMethod<classname::BoundaryNormalGradientLoop>(                      \
        objectname,                                                                                \
        &classname::computeBoundaryNormalGradient<classname> !=                                    \
            classname::defaultBoundaryNormalGradient<classname>());                                \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  static char combineNames(kokkos_dispatcher_linear_fv_boundary_condition_##classname,             \
                           __COUNTER__) = registerKokkosLinearFVBoundaryCondition##classname()

#define registerKokkosLinearFVBoundaryCondition(app, classname)                                    \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosLinearFVBoundaryConditionFunction(classname, #classname)

#define registerKokkosLinearFVBoundaryConditionAliased(app, classname, alias)                      \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosLinearFVBoundaryConditionFunction(classname, alias)

// Material

#define callRegisterKokkosMaterialFunction(classname, objectname)                                  \
  static char registerKokkosMaterial##classname()                                                  \
  {                                                                                                \
    Moose::Kokkos::registerMaterialDispatchers<classname>(objectname);                             \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_material_##classname, __COUNTER__) = \
      registerKokkosMaterial##classname()

#define registerKokkosMaterial(app, classname)                                                     \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosMaterialFunction(classname, #classname)

#define registerKokkosMaterialAliased(app, classname, alias)                                       \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosMaterialFunction(classname, alias)

// AD Material

#define callRegisterKokkosADMaterialFunction(classname, objectname)                                \
  static char registerKokkosADMaterial##classname()                                                \
  {                                                                                                \
    static_assert(Moose::Kokkos::HasMaxADSlots<classname>::value,                                  \
                  "A Kokkos AD material must declare 'static constexpr unsigned int "              \
                  "max_ad_slots', the number of derivative directions its properties read: one "   \
                  "for each coupled value and three for each coupled gradient.");                  \
                                                                                                   \
    Moose::Kokkos::DispatcherRegistry::setProperty(                                                \
        "max_ad_slots", objectname, classname::max_ad_slots);                                      \
    Moose::Kokkos::DispatcherRegistry::setProperty(                                                \
        "max_ad_displaced_slots", objectname, Moose::Kokkos::ad_displaced_slots<classname>);       \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_ad_material_##classname,             \
                                            __COUNTER__) = registerKokkosADMaterial##classname()

#define registerKokkosADMaterial(app, classname)                                                   \
  registerKokkosMaterial(app, classname);                                                          \
  callRegisterKokkosADMaterialFunction(classname, #classname)

#define registerKokkosADMaterialAliased(app, classname, alias)                                     \
  registerKokkosMaterialAliased(app, classname, alias);                                            \
  callRegisterKokkosADMaterialFunction(classname, alias)

// AuxKernel

#define callRegisterKokkosAuxKernelFunction(classname, objectname)                                 \
  static char registerKokkosAuxKernel##classname()                                                 \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    DispatcherRegistry::addDispatcher<classname::ElementLoop, classname>(objectname);              \
    DispatcherRegistry::addDispatcher<classname::NodeLoop, classname>(objectname);                 \
    DispatcherRegistry::addDispatcher<classname::MassMatrixLoop, classname>(objectname);           \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_auxkernel_##classname,               \
                                            __COUNTER__) = registerKokkosAuxKernel##classname()

#define registerKokkosAuxKernel(app, classname)                                                    \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosAuxKernelFunction(classname, #classname)

#define registerKokkosAuxKernelAliased(app, classname, alias)                                      \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosAuxKernelFunction(classname, alias)

// UserObject

#define callRegisterKokkosUserObjectFunction(classname, objectname)                                \
  static char registerKokkosUserObject##classname()                                                \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    DispatcherRegistry::addDeformationDispatcher<classname::DefaultLoop, classname>(objectname);   \
    DispatcherRegistry::addDeformationReducer<classname::ReducerLoop, classname>(objectname);      \
                                                                                                   \
    DispatcherRegistry::hasDeformationUserMethod<classname::DefaultLoop>(                          \
        objectname, &classname::execute<classname> != classname::defaultExecute<classname>());     \
    DispatcherRegistry::hasDeformationUserMethod<classname::ReducerLoop>(                          \
        objectname, &classname::reduce<classname> != classname::defaultReduce<classname>());       \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_dispatcher_userobject_##classname,              \
                                            __COUNTER__) = registerKokkosUserObject##classname()

#define registerKokkosUserObject(app, classname)                                                   \
  registerMooseObject(app, classname);                                                             \
  callRegisterKokkosUserObjectFunction(classname, #classname)

#define registerKokkosUserObjectAliased(app, classname, alias)                                     \
  registerMooseObjectAliased(app, classname, alias);                                               \
  callRegisterKokkosUserObjectFunction(classname, alias)

// User-defined parallel operation registry

#define registerKokkosAdditionalOperation(classname, operation)                                    \
  static char registerKokkos##classname##operation()                                               \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    DispatcherRegistry::addDispatcher<classname::operation, classname>(#classname);                \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_##classname##_##operation, __COUNTER__) =       \
      registerKokkos##classname##operation()

#define registerKokkosAdditionalDeformationOperation(classname, operation)                         \
  static char registerKokkosDeformation##classname##operation()                                    \
  {                                                                                                \
    using namespace Moose::Kokkos;                                                                 \
                                                                                                   \
    DispatcherRegistry::addDeformationDispatcher<classname::operation, classname>(#classname);     \
                                                                                                   \
    return 0;                                                                                      \
  }                                                                                                \
                                                                                                   \
  [[maybe_unused]] static char combineNames(kokkos_deformation_##classname##_##operation,          \
                                            __COUNTER__) =                                         \
      registerKokkosDeformation##classname##operation()
