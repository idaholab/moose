//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosDispatcher.h"

#include <algorithm>
#include <chrono>

namespace Moose::Kokkos
{

std::size_t
stageWarpRounds(const unsigned int team_size,
                const unsigned int elem_threads,
                const unsigned int warp_size,
                const unsigned int n_items)
{
  std::size_t rounds = 0;
  for (unsigned int first = 0; first < team_size; first += warp_size)
  {
    // The lowest rank of a warp is zero when the warp holds the first thread of an element or side
    const auto rank = first % elem_threads;
    const auto lowest = rank + std::min(warp_size, team_size - first) > elem_threads ? 0 : rank;
    if (lowest < n_items)
      rounds += (n_items - lowest + elem_threads - 1) / elem_threads;
  }
  return rounds;
}

ElemThreadsCost
elemThreadsCost(const TeamLaunch & launch,
                const unsigned int resident_teams,
                const std::vector<unsigned int> & stage_items,
                const unsigned int warp_size)
{
  ElemThreadsCost cost;
  unsigned int most_items = 0;
  for (const auto n : stage_items)
  {
    cost.rounds += stageWarpRounds(launch.team_size, launch.elem_threads, warp_size, n);
    most_items = std::max(most_items, n);
  }
  cost.rounds *= launch.league_size;

  // An element or side has min(element threads, items) threads with an item in a stage
  const std::size_t team_elems = launch.team_size / launch.elem_threads;
  cost.busy = std::size_t(resident_teams) * team_elems * std::min(launch.elem_threads, most_items);
  return cost;
}

std::vector<std::size_t>
paretoElemThreadsCosts(const std::vector<ElemThreadsCost> & costs)
{
  auto dominates = [](const ElemThreadsCost & a, const ElemThreadsCost & b)
  {
    return a.rounds <= b.rounds && a.busy >= b.busy && (a.rounds < b.rounds || a.busy > b.busy);
  };

  std::vector<std::size_t> kept;
  for (const auto i : index_range(costs))
    if (std::none_of(costs.begin(),
                     costs.end(),
                     [&](const ElemThreadsCost & other) { return dominates(other, costs[i]); }))
      kept.push_back(i);
  return kept;
}

template <typename Launch>
void
LaunchTuner<Launch>::setCandidates(std::vector<Launch> candidates)
{
  mooseAssert(!candidates.empty(), "A launch tuner needs a candidate");

  _candidates = std::move(candidates);
  _seconds.assign(_candidates.size(), 0);
  _current = 0;
  // A single candidate needs no timing
  _timed = _candidates.size() == 1 ? 1 : 0;
  _warm = false;
  _sets = 1;
}

template <typename Launch>
void
LaunchTuner<Launch>::addCandidates(std::vector<Launch> candidates)
{
  ++_sets;
  if (candidates.empty())
    return;

  // The tuner does not time a single first candidate, so it joins the added candidates
  if (_candidates.size() == 1)
    _timed = 0;

  _current = _timed;
  _candidates.insert(_candidates.end(), candidates.begin(), candidates.end());
  _seconds.resize(_candidates.size(), 0);
}

template <typename Launch>
void
LaunchTuner<Launch>::record(const double seconds)
{
  _seconds[_current] = seconds;

  if (++_timed < _candidates.size())
    _current = _timed;
  else
    _current = std::min_element(_seconds.begin(), _seconds.end()) - _seconds.begin();
}

template class LaunchTuner<TeamLaunch>;
template class LaunchTuner<RangeLaunch>;

#if defined(MOOSE_ENABLE_KOKKOS_GPU) && defined(KOKKOS_ENABLE_CUDA)
namespace
{
// KOKKOS_IMPL_CUDA_SAFE_CALL names Kokkos unqualified, which resolves to Moose::Kokkos here
void
check(const cudaError_t error, const char * call)
{
  ::Kokkos::Impl::cuda_internal_safe_call(error, call, __FILE__, __LINE__);
}

/**
 * Host function that holds a stream until the timer opens it. A dispatch that waits for the device
 * while it enqueues cannot complete while the stream is held, so the hold ends after a timeout. The
 * timeout exceeds the host time to enqueue a dispatch by two orders of magnitude.
 */
void CUDART_CB
holdStream(void * open)
{
  constexpr auto timeout = std::chrono::milliseconds(1);
  const auto begin = std::chrono::steady_clock::now();
  const auto & flag = *static_cast<const std::atomic<bool> *>(open);
  while (!flag.load(std::memory_order_acquire) &&
         std::chrono::steady_clock::now() - begin < timeout)
    ;
}
} // namespace

DispatchTimer::DispatchTimer() : _stream(ExecSpace().cuda_stream())
{
  check(cudaEventCreate(&_start), "cudaEventCreate");
  check(cudaEventCreate(&_end), "cudaEventCreate");
}

DispatchTimer::~DispatchTimer()
{
  // The host function reads this timer until it returns
  if (_holding)
  {
    _open.store(true, std::memory_order_release);
    cudaStreamSynchronize(_stream);
  }
  cudaEventDestroy(_start);
  cudaEventDestroy(_end);
}

void
DispatchTimer::start()
{
  _open.store(false, std::memory_order_relaxed);
  check(cudaLaunchHostFunc(_stream, holdStream, &_open), "cudaLaunchHostFunc");
  _holding = true;
  check(cudaEventRecord(_start, _stream), "cudaEventRecord");
}

double
DispatchTimer::stop()
{
  check(cudaEventRecord(_end, _stream), "cudaEventRecord");
  _open.store(true, std::memory_order_release);
  ::Kokkos::fence();
  _holding = false;

  float ms = 0;
  check(cudaEventElapsedTime(&ms, _start, _end), "cudaEventElapsedTime");
  return 1e-3 * ms;
}
#else
DispatchTimer::DispatchTimer() {}

DispatchTimer::~DispatchTimer() {}

void
DispatchTimer::start()
{
  ::Kokkos::fence();
  _timer.reset();
}

double
DispatchTimer::stop()
{
  ::Kokkos::fence();
  return _timer.seconds();
}
#endif

DispatcherRegistry &
DispatcherRegistry::getRegistry()
{
  static DispatcherRegistry * registry = nullptr;
  if (!registry)
    registry = new DispatcherRegistry();
  return *registry;
}

unsigned int
DispatcherRegistry::getProperty(const std::string & property, const std::string & name)
{
  auto it = getRegistry()._properties.find(std::make_pair(property, name));
  if (it == getRegistry()._properties.end())
    mooseError("Kokkos object property '",
               property,
               "' not registered for object type '",
               name,
               "'. Double check that you used Kokkos-specific registration macro.");
  return it->second;
}

} // namespace Moose::Kokkos
