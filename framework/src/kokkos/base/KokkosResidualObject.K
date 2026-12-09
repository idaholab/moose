//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosResidualObject.h"

#include "FEProblemBase.h"

#include <algorithm>
#include <map>
#include <optional>
#include <utility>

namespace Moose::Kokkos
{

InputParameters
ResidualObject::validParams()
{
  auto params = ::ResidualObject::validParams();

  params.makeParamNotRequired<NonlinearVariableName>("variable");
  params.addParam<std::vector<NonlinearVariableName>>(
      "variables", "The names of the variables that this residual object operates on");

  addDeformationParams(params);

  params.addPrivateParam<bool>(MooseBase::kokkos_object_param, true);

  return params;
}

ResidualObject::ResidualObject(const InputParameters & parameters,
                               Moose::VarFieldType field_type,
                               bool nodal)
  : ::ResidualObject(parameters, nodal),
    MeshHolder(*_fe_problem.mesh().getKokkosMesh()),
    AssemblyHolder(_fe_problem.kokkosAssembly()),
    FESystemHolder(_fe_problem.getKokkosFESystems()),
    _vars(getMooseVariables(field_type)),
    _dimension(_fe_problem.mesh().dimension()),
    _t(TransientInterface::_t),
    _t_old(TransientInterface::_t_old),
    _t_step(TransientInterface::_t_step),
    _dt(TransientInterface::_dt),
    _dt_old(TransientInterface::_dt_old)
{
  _kokkos_var.init(_vars);
}

std::vector<MooseVariableFieldBase *>
ResidualObject::getMooseVariables(Moose::VarFieldType field_type)
{
  const auto var_param_name = parameters().varParamName();

  std::vector<NonlinearVariableName> names;

  if (var_param_name == "variable")
    names.push_back(getParam<NonlinearVariableName>("variable"));
  else
    names = getParam<std::vector<NonlinearVariableName>>("variables");

  std::vector<MooseVariableFieldBase *> vars;

  for (const auto & name : names)
    vars.push_back(
        &_subproblem.getVariable(_tid, name, Moose::VarKindType::VAR_SOLVER, field_type));

  for (unsigned int i = 1; i < vars.size(); ++i)
  {
    if (vars[0]->sys().number() != vars[i]->sys().number())
      mooseError("For multi-variable kernels/BCs, all variables should reside in the same system.");

    if (vars[0]->feType() != vars[i]->feType())
      mooseError("For multi-variable kernels/BCs, all variables should have the same FE family "
                 "and order.");
  }

  for (const auto var : vars)
    if (var->isVector() && field_type != Moose::VarFieldType::VAR_FIELD_VECTOR)
      paramError(var_param_name, "Vector variable specified to a scalar Kokkos residual object.");

  return vars;
}

ResidualObject::ResidualObject(const ResidualObject & object)
  : ::ResidualObject(object, {}),
    MeshHolder(object),
    AssemblyHolder(object),
    FESystemHolder(object),
    _vars(object._vars),
    _kokkos_var(object._kokkos_var),
    _deformation(object._deformation),
    _thread(object._thread),
    _dimension(object._dimension),
    _t(object._t),
    _t_old(object._t_old),
    _t_step(object._t_step),
    _dt(object._dt),
    _dt_old(object._dt_old),
    _precompute_layout(object._precompute_layout),
    _ad_layout(object._ad_layout),
    _displacement_layout(object._displacement_layout)
{
  // Tags may be added to the governing tag sets held by the TaggingInterface later than the time
  // that the primary constructor is run. So it's more robust to build our tag set, immediately
  // before being dispatched to device, from the governing TaggingInterface set instead of relying
  // on copying the tag set from object's \p _vector_tags and \p _matrix_tags arrays.
  // The arrays of the copied object cache the sets, so that a dispatch allocates and copies them
  // only when a set changes.
  object._vector_tags.assignIfChanged(object.getVectorTags({}));
  object._matrix_tags.assignIfChanged(object.getMatrixTags({}));
  _vector_tags = object._vector_tags;
  _matrix_tags = object._matrix_tags;
}

namespace
{
using ResidualTeamPolicy = TeamPolicy<ResidualObject::ResidualLoop>;

/**
 * Get whether a team launch fits the backend. On CUDA, the team size limit of the dispatcher holds
 * the scratch, the team reduction space, and the static shared memory of the launch within the
 * shared memory limit of a CUDA block. That limit exceeds scratch_size_max(0), which reserves the
 * reduction space of 1024 threads and a margin. The other backends need scratch_size_max(0).
 * @param dispatcher The team dispatcher
 * @param launch The team launch
 */
bool
teamLaunchFits(const DispatcherBase & dispatcher, const TeamLaunch & launch)
{
#if !defined(MOOSE_ENABLE_KOKKOS_GPU) || !defined(KOKKOS_ENABLE_CUDA)
  if (launch.scratch_bytes > static_cast<std::size_t>(ResidualTeamPolicy::scratch_size_max(0)))
    return false;
#endif
  return launch.team_size <= dispatcher.teamSizeMax(launch);
}

/**
 * Get the candidate launches of a team operation whose teams each assemble several elements or
 * sides of one block. The candidates hold one to as many elements or sides as fit within the
 * scratch limit, the team size limit of the backend, and the elements or sides of a block. The
 * time of a launch follows the warp instructions, the cycles per instruction, which fall as the L1
 * grows, and the resident warps.
 * The candidates of one class of warps per team and resident teams per streaming multiprocessor
 * have the same resident warps and nearly the same barrier cost. Within a class, the launch of the
 * most elements or sides idles the fewest lanes, and its larger scratch takes only a small part of
 * the L1 from the others. So the tuner times only the launch of the most elements or sides of each
 * class. On hex8 and hex27 assembly, the fastest of these launches is within a few percent of the
 * fastest candidate, which is the noise of one timed dispatch, and the class count is a fraction
 * of the candidates.
 * Each candidate has one element thread per needed thread, and refineElemThreads() adds more
 * element threads to the fastest one.
 * @param dispatcher The team dispatcher
 * @param n_items The number of elements or sides of a block
 * @param n_blocks The number of blocks, each with its own teams
 * @param threads The number of threads that one element or side needs
 * @param layout The scratch layout, whose bytes(team_elems) gives the scratch bytes of a team of
 * team_elems elements or sides
 * @returns The number of element threads and the candidate launches
 */
template <typename Layout>
std::pair<unsigned int, std::vector<TeamLaunch>>
elemThreadsCandidates(const DispatcherBase & dispatcher,
                      const ThreadID n_items,
                      const ThreadID n_blocks,
                      const unsigned int threads,
                      const Layout & layout)
{
  // The warp size of a GPU backend, or the vector length limit of a host backend
  const std::size_t warp_size = ResidualTeamPolicy::vector_length_max();

  auto candidate = [&](const unsigned int threads_per_elem, const unsigned int team_elems)
  {
    TeamLaunch launch;
    launch.team_size = threads_per_elem * team_elems;
    launch.league_size = n_blocks * ((n_items + team_elems - 1) / team_elems);
    launch.scratch_bytes = layout.bytes(team_elems);
    launch.elem_threads = threads_per_elem;
    return launch;
  };

  // Registers may cap the team size below the threads of one element or side. The team size limit
  // depends on the scratch alone, not on the team size of the launch.
  const auto threads_per_elem =
      std::max(1u, std::min(threads, dispatcher.teamSizeMax(candidate(threads, 1))));

  // The launch of the most elements or sides of each class of warps per team and resident teams.
  // The scratch and the team size grow with the elements or sides of the team, so the first
  // launch that does not fit ends the candidates, and a later launch of a class replaces an
  // earlier one.
  std::map<std::pair<std::size_t, unsigned int>, TeamLaunch> classes;
  for (const auto team_elems : make_range(ThreadID(1), n_items + 1))
  {
    const auto launch = candidate(threads_per_elem, team_elems);
    if (team_elems > 1 && !teamLaunchFits(dispatcher, launch))
      break;

    const std::size_t team_warps = (launch.team_size + warp_size - 1) / warp_size;
    classes[{team_warps, dispatcher.residentTeams(launch)}] = launch;
  }

  std::vector<TeamLaunch> launches;
  for (const auto & [_, launch] : classes)
    launches.push_back(launch);
  return {threads_per_elem, launches};
}

/**
 * Add the element thread refinements of the fastest candidate to a launch tuner once it has timed
 * its first candidates. The refinements keep the chunk and the kernel variant of the fastest
 * candidate. The stage loops of an element or side stride by the element thread count, so more
 * element threads share the same work. They change the warp instructions only by the lanes that
 * idle at the loop ends, and they can raise the resident warps per streaming multiprocessor
 * without more scratch. The smaller scratch of one element or side per team can raise the resident
 * teams, so that larger element thread counts keep their resident warps. These gains are largest
 * when the scratch limits the resident teams. The refinements are the launches:
 * - of the elements or sides per team of the fastest candidate, at each element thread count up to
 *   the next multiple of the shared memory bank row,
 * - of one element or side per team, at each larger multiple of the bank row.
 *
 * The tuner times only the launches that no launch, including the fastest candidate, dominates on
 * two costs (see elemThreadsCost()): the warp rounds of the stage loops, and the busy threads of
 * the stage of the most items. The warp rounds count the issued loop iterations. The busy threads
 * hide the latency of the shared memory and global loads. Launches of equal costs can differ in
 * time, so the tuner times each of them. Element thread counts below the threads that an element or
 * side needs are never faster, because they add rounds at no gain in busy threads.
 * @param tuner The launch tuner
 * @param dispatcher The callable that gives the team dispatcher of a launch
 * @param n_items The number of elements or sides of a block
 * @param n_blocks The number of blocks, each with its own teams
 * @param layout The scratch layout, whose bytes(1) at the chunk of a launch gives the scratch bytes
 * of one element or side
 * @param stage_items The callable that gives, for a launch, the number of items of an element or
 * side of each stage loop
 */
template <typename Dispatcher, typename Layout, typename StageItems>
void
refineElemThreads(TeamLaunchTuner & tuner,
                  Dispatcher && dispatcher,
                  const ThreadID n_items,
                  const ThreadID n_blocks,
                  Layout layout,
                  StageItems && stage_items)
{
  if (!tuner.tuned() || tuner.candidateSets() != 1)
    return;

  const auto pick = tuner.launch();
  const auto & pick_dispatcher = dispatcher(pick);
  constexpr auto row = reals_per_shmem_bank_row;
  const auto team_elems = pick.team_size / pick.elem_threads;
  const auto aligned = (pick.elem_threads + row - 1) / row * row;

  // The fastest candidate comes first and takes part in the ranking
  std::vector<TeamLaunch> launches{pick};
  for (const auto threads_per_elem : make_range(pick.elem_threads + 1, aligned + 1))
  {
    auto launch = pick;
    launch.elem_threads = threads_per_elem;
    launch.team_size = threads_per_elem * team_elems;
    if (!teamLaunchFits(pick_dispatcher, launch))
      break;
    launches.push_back(launch);
  }

  auto one = pick;
  one.league_size = n_blocks * n_items;
  layout.qp_chunk = pick.qp_chunk;
  one.scratch_bytes = layout.bytes(1);
  // With one element or side per team, the counts up to the aligned one are already launches
  const auto first_one = team_elems > 1 ? pick.elem_threads / row * row + row : aligned + row;
  for (auto threads_per_elem = first_one;; threads_per_elem += row)
  {
    one.elem_threads = threads_per_elem;
    one.team_size = threads_per_elem;
    if (!teamLaunchFits(pick_dispatcher, one))
      break;
    launches.push_back(one);
  }

  const auto items = stage_items(pick);
  const unsigned int warp_size = ResidualTeamPolicy::vector_length_max();
  std::vector<ElemThreadsCost> costs;
  for (const auto & launch : launches)
    costs.push_back(
        elemThreadsCost(launch, pick_dispatcher.residentTeams(launch), items, warp_size));

  std::vector<TeamLaunch> kept;
  for (const auto k : paretoElemThreadsCosts(costs))
    if (k)
      kept.push_back(launches[k]);
  tuner.addCandidates(std::move(kept));
}

/**
 * Get the number of items of an element or side of each stage loop of an assembly whose loops run
 * once per chunk of the quadrature points
 * @param max_qps The maximum number of quadrature points of an element or side
 * @param qp_chunk The number of quadrature points per chunk
 * @param chunk_items The callable that appends the items of the stage loops of a chunk of a number
 * of quadrature points to a vector
 * @param items The items of the stage loops that run once per element or side, before the chunks
 */
template <typename ChunkItems>
std::vector<unsigned int>
chunkedStageItems(const unsigned int max_qps,
                  const unsigned int qp_chunk,
                  ChunkItems && chunk_items,
                  std::vector<unsigned int> items = {})
{
  for (unsigned int qp_begin = 0; qp_begin < max_qps; qp_begin += qp_chunk)
    chunk_items(std::min(qp_chunk, max_qps - qp_begin), items);
  return items;
}

/**
 * Set the candidates of a launch tuner. The first dispatch, which the tuner does not time, requests
 * the most scratch memory, so that the one-time setup of a large shared memory request falls
 * outside the timed dispatches.
 * @param tuner The launch tuner
 * @param launches The candidate launches
 */
void
setTeamCandidates(TeamLaunchTuner & tuner, std::vector<TeamLaunch> launches)
{
  std::stable_sort(launches.begin(),
                   launches.end(),
                   [](const TeamLaunch & a, const TeamLaunch & b)
                   { return a.scratch_bytes > b.scratch_bytes; });
  tuner.setCandidates(std::move(launches));
}

/**
 * Get the candidate launches of a team operation whose scratch holds one chunk of the quadrature
 * points of each element or side at a time. The chunk is a launch parameter. Each chunk count n
 * has the chunk ceil(max_qps / n). The launches of the fewest chunks that fit the scratch limit
 * are all candidates. A larger chunk count adds warp instructions, because the contraction and the
 * accumulation run once per chunk. Its smaller scratch can only raise the resident warps per
 * streaming multiprocessor. So each larger chunk count adds one candidate: its launch of the most
 * resident warps, and only when these exceed the resident warps of every launch of fewer chunks.
 * Of equal resident warps, the launch of the fewest warps per team waits the least at a barrier.
 * @param dispatcher The team dispatcher, whose kernel sets the resident teams
 * @param layout The scratch layout, whose chunk this function sets
 * @param assembly The name of the assembly for the error message
 * @param candidates The callable that gives the candidate launches of a layout
 * @returns The candidate launches, each with its chunk
 */
template <typename Layout, typename Candidates>
std::vector<TeamLaunch>
qpChunkCandidates(const DispatcherBase & dispatcher,
                  Layout layout,
                  const char * assembly,
                  Candidates && candidates)
{
  const auto scratch_max = ResidualTeamPolicy::scratch_size_max(0);
  const auto max_qps = layout.max_qps;
  auto chunk = [max_qps](const unsigned int n_chunks)
  { return (max_qps + n_chunks - 1) / n_chunks; };
  auto bytes = [&layout](const unsigned int qp_chunk)
  {
    layout.qp_chunk = qp_chunk;
    return layout.bytes(1);
  };

  unsigned int fewest = 1;
  while (fewest < max_qps && bytes(chunk(fewest)) > scratch_max)
    ++fewest;
  if (bytes(chunk(fewest)) > scratch_max)
    mooseError(assembly,
               " needs ",
               layout.bytes(1),
               " bytes of scratch memory per element or side, more than the limit of ",
               scratch_max,
               " bytes.");

  const std::size_t warp_size = ResidualTeamPolicy::vector_length_max();
  auto resident_warps = [&](const TeamLaunch & launch)
  {
    return (launch.team_size + warp_size - 1) / warp_size * dispatcher.residentTeams(launch);
  };

  auto launches = candidates(layout);
  std::size_t most = 0;
  for (auto & launch : launches)
  {
    launch.qp_chunk = layout.qp_chunk;
    most = std::max(most, resident_warps(launch));
  }

  // A layout whose scratch does not shrink with the chunk has no chunk dimension
  const auto fewest_bytes = layout.bytes(1);
  if (bytes(1) == fewest_bytes)
    return launches;

  for (const auto n_chunks : make_range(fewest + 1, max_qps + 1))
  {
    // A chunk count whose chunk equals the chunk of a smaller count runs that smaller count
    const auto qp_chunk = chunk(n_chunks);
    if ((max_qps + qp_chunk - 1) / qp_chunk != n_chunks)
      continue;

    bytes(qp_chunk);
    std::optional<TeamLaunch> pick;
    std::size_t pick_warps = 0;
    for (const auto & launch : candidates(layout))
      if (const auto warps = resident_warps(launch);
          warps > pick_warps || (pick && warps == pick_warps && launch.team_size < pick->team_size))
      {
        pick = launch;
        pick_warps = warps;
      }

    if (pick && pick_warps > most)
    {
      pick->qp_chunk = qp_chunk;
      launches.push_back(*pick);
      most = pick_warps;
    }
  }

  return launches;
}

/**
 * Get the launch tuner of a team operation whose teams each assemble several elements or sides,
 * with the candidates of elemThreadsCandidates() over the chunks of qpChunkCandidates(), and then
 * the refinements of refineElemThreads(). The tuner key holds the scratch reals of an element
 * or side without chunks.
 * @param dispatcher The team dispatcher
 * @param n_items The number of elements or sides of a block
 * @param n_blocks The number of blocks, each with its own teams
 * @param threads The number of threads that one element or side needs
 * @param layout The scratch layout
 * @param assembly The name of the assembly for the error message
 * @param stage_items The callable that gives, for a launch, the number of items of an element or
 * side of each stage loop
 */
template <typename Layout, typename StageItems>
TeamLaunchTuner &
elemThreadsLaunches(DispatcherBase & dispatcher,
                    const ThreadID n_items,
                    const ThreadID n_blocks,
                    const unsigned int threads,
                    Layout layout,
                    const char * assembly,
                    StageItems && stage_items)
{
  layout.qp_chunk = layout.max_qps;
  auto & tuner = dispatcher.teamLaunchTuner({n_items, n_blocks, threads, layout.elemReals()});
  if (tuner.empty())
    setTeamCandidates(
        tuner,
        qpChunkCandidates(dispatcher,
                          layout,
                          assembly,
                          [&](const Layout & chunked)
                          {
                            return elemThreadsCandidates(
                                       dispatcher, n_items, n_blocks, threads, chunked)
                                .second;
                          }));
  refineElemThreads(
      tuner,
      [&](const TeamLaunch &) -> const DispatcherBase & { return dispatcher; },
      n_items,
      n_blocks,
      layout,
      stage_items);
  return tuner;
}

/**
 * Get whether a tile size of stage 2 of the displacement Jacobian may be the fastest for a launch.
 * A thread assembles r x r entries per component and tile, and a warp runs a tile round while one
 * of its threads has a tile left. Per round, the warp issues loads in proportion to r, and FMAs
 * and accumulations in proportion to r^2. A tile size whose warps issue at least the loads and the
 * FMAs of a smaller tile size cannot be faster, because its kernel also holds at least as many
 * registers.
 * @param tile The tile size
 * @param threads_per_elem The number of element threads
 * @param team_size The number of threads of a team
 * @param warp_size The number of threads of a warp
 * @param max_idofs The maximum number of test functions
 * @param max_jdofs The maximum number of trial functions
 */
bool
displacementTileCandidate(const unsigned int tile,
                          const unsigned int threads_per_elem,
                          const unsigned int team_size,
                          const unsigned int warp_size,
                          const unsigned int max_idofs,
                          const unsigned int max_jdofs)
{
  // Tile rounds summed over the warps of a team. The tiles of a thread lie at a stride of the
  // element thread count from its rank, so the thread of the lowest rank of a warp has the most
  // tiles.
  auto issues = [&](const unsigned int r)
  {
    const std::size_t n_tiles = (max_idofs + r - 1) / r * ((max_jdofs + r - 1) / r);
    std::size_t rounds = 0;
    for (unsigned int first = 0; first < team_size; first += warp_size)
    {
      std::size_t warp = 0;
      for (const auto t : make_range(first, std::min(first + warp_size, team_size)))
        if (const auto rank = t % threads_per_elem; rank < n_tiles)
          warp = std::max(warp, (n_tiles - rank + threads_per_elem - 1) / threads_per_elem);
      rounds += warp;
    }
    return std::make_pair(rounds * r, rounds * r * r);
  };

  const auto [loads, fmas] = issues(tile);
  for (const auto r : make_range(1u, tile))
    if (const auto [smaller_loads, smaller_fmas] = issues(r);
        smaller_loads <= loads && smaller_fmas <= fmas)
      return false;
  return true;
}
} // namespace

void
ResidualObject::dispatchPrecomputed(DispatcherBase & dispatcher,
                                    const PrecomputeFamily family,
                                    const ThreadID n_elems,
                                    const unsigned int max_qps,
                                    const std::vector<std::vector<unsigned int>> & columns)
{
  // One block per component and column variable, each with its own teams
  const ThreadID n_blocks = columns.size() * columns[0].size();
  if (!n_elems || !n_blocks)
    return;

  if (family != PrecomputeFamily::Residual)
    requestElemCsrMaps(columns);

  const auto & assembly = kokkosAssembly();
  const auto & sys = kokkosSystem(_kokkos_var.sys());
  const auto n_elem_types = kokkosMesh().getNumLocalElementTypes();

  auto max_dofs = [&](const unsigned int var)
  {
    if (sys.isScalarVariable(var))
      return sys.getNumScalarDofs(var);

    unsigned int n = 1;
    const auto fe = sys.getFETypeID(var);
    for (const auto type : make_range(n_elem_types))
      n = std::max(n, assembly.getNumDofs(type, fe));
    return n;
  };

  auto & layout = _precompute_layout;
  layout = PrecomputeScratchLayout();
  layout.max_qps = max_qps;
  layout.size = DispatcherRegistry::getProperty(precomputeStoredSizeProperty(family), type());
  if (family != PrecomputeFamily::Residual)
    for (const auto & vars : columns)
      for (const auto var : vars)
        layout.max_jdofs = std::max(layout.max_jdofs, max_dofs(var));

  // Each chunk has a stage loop over its quadrature points, which stores the terms, and one over
  // the entries, which contracts them. The items of the contraction are those of one slice. The
  // components share their finite element type.
  const auto max_entries = max_dofs(_kokkos_var.var()) * layout.max_jdofs;
  auto stage_items = [&](const TeamLaunch & launch)
  {
    return chunkedStageItems(max_qps,
                             launch.qp_chunk,
                             [&](const unsigned int n_chunk_qps, std::vector<unsigned int> & items)
                             { items.insert(items.end(), {n_chunk_qps, max_entries}); });
  };

  auto & tuner = elemThreadsLaunches(
      dispatcher, n_elems, n_blocks, max_qps, layout, "The precompute assembly", stage_items);
  layout.qp_chunk = tuner.launch().qp_chunk;
  layout.elem_threads = tuner.launch().elem_threads;
  layout.block_teams = tuner.launch().league_size / n_blocks;

  // The entry sums of an element or side split into slices over the threads beyond the widest
  // entry set. The partial sums overwrite the scratch, which must hold one per thread.
  layout.slices = std::max(1u, std::min(layout.elem_threads, layout.elemReals()) / max_entries);

  tuner.run([&](const TeamLaunch & launch) { dispatcher.parallelForTeams(launch); });
}

void
ResidualObject::requestElemCsrMaps(const std::vector<std::vector<unsigned int>> & columns)
{
  for (const auto comp : index_range(columns))
    for (const auto jvar : columns[comp])
      kokkosSystem(_kokkos_var.sys(comp)).requestElemCsrMap(_kokkos_var.var(comp), jvar);
}

void
ResidualObject::computePrecomputedResidual(const ThreadID n_elems, const unsigned int max_qps)
{
  if (!_residual_dispatcher)
    _residual_dispatcher = buildDeformationDispatcher<ResidualLoop>(this);

  std::vector<std::vector<unsigned int>> columns;
  for (const auto comp : make_range(_kokkos_var.components()))
    columns.push_back({_kokkos_var.var(comp)});

  dispatchPrecomputed(*_residual_dispatcher, PrecomputeFamily::Residual, n_elems, max_qps, columns);
}

void
ResidualObject::computePrecomputedJacobian(const ThreadID n_elems,
                                           const unsigned int max_qps,
                                           const bool scalar_jacobian)
{
  const auto & sys = kokkosSystem(_kokkos_var.sys());
  const auto n_comps = _kokkos_var.components();

  // The column variables of each component, which must have the same count for all components
  auto columns = [&](auto && coupling, const char * kind)
  {
    std::vector<std::vector<unsigned int>> vars(n_comps);
    for (const auto comp : make_range(n_comps))
    {
      const auto & coupled = coupling(_kokkos_var.var(comp));
      if (coupled.size() != coupling(_kokkos_var.var()).size())
        mooseError("For multi-variable kernels/BCs, all variables should have the same number of "
                   "off-diagonal ",
                   kind,
                   "coupling variables.");
      for (const auto k : make_range(coupled.size()))
        vars[comp].push_back(coupled[k]);
    }
    return vars;
  };

  if (hasDeformationUserMethod<JacobianLoop>())
  {
    if (!_jacobian_dispatcher)
      _jacobian_dispatcher = buildDeformationDispatcher<JacobianLoop>(this);

    std::vector<std::vector<unsigned int>> diagonal;
    for (const auto comp : make_range(n_comps))
      diagonal.push_back({_kokkos_var.var(comp)});

    dispatchPrecomputed(
        *_jacobian_dispatcher, PrecomputeFamily::Jacobian, n_elems, max_qps, diagonal);
  }

  if (hasDeformationUserMethod<OffDiagJacobianLoop>())
  {
    if (!_offdiag_jacobian_dispatcher)
      _offdiag_jacobian_dispatcher = buildDeformationDispatcher<OffDiagJacobianLoop>(this);

    auto field_coupling = [&](const unsigned int var) -> const Array<unsigned int> &
    { return sys.getFieldCoupling(var); };
    dispatchPrecomputed(*_offdiag_jacobian_dispatcher,
                        PrecomputeFamily::OffDiagJacobian,
                        n_elems,
                        max_qps,
                        columns(field_coupling, ""));
  }

  if (scalar_jacobian && hasDeformationUserMethod<OffDiagJacobianScalarLoop>())
  {
    if (!_offdiag_jacobian_scalar_dispatcher)
      _offdiag_jacobian_scalar_dispatcher =
          buildDeformationDispatcher<OffDiagJacobianScalarLoop>(this);

    auto scalar_coupling = [&](const unsigned int var) -> const Array<unsigned int> &
    { return sys.getScalarCoupling(var); };
    dispatchPrecomputed(*_offdiag_jacobian_scalar_dispatcher,
                        PrecomputeFamily::OffDiagJacobianScalar,
                        n_elems,
                        max_qps,
                        columns(scalar_coupling, "scalar "));
  }

  // An object posed on the current configuration assembles its Jacobian with respect to the
  // displacements from its own hooks
  if (_deformation.displaced())
    dispatchDisplacementJacobian(n_elems, max_qps);
}

void
ResidualObject::dispatchADTeams(DispatcherBase & dispatcher,
                                const ThreadID n_items,
                                const unsigned int max_qps,
                                const unsigned int slots,
                                const ADSlotTables & tables)
{
  // One block per component of the residual variable, each with its own teams
  const ThreadID n_blocks = _kokkos_var.components();
  if (!n_items)
    return;

  // The Jacobian contraction planes hold the trial functions of the widest column variable
  auto & layout = _ad_layout;
  layout = ADScratchLayout();
  layout.max_qps = max_qps;
  layout.slots = slots;

  const auto & assembly = kokkosAssembly();
  const auto n_elem_types = kokkosMesh().getNumLocalElementTypes();

  if (slots)
  {
    std::vector<std::vector<unsigned int>> columns(n_blocks);
    for (const auto comp : make_range(n_blocks))
      for (const auto & block : tables.hostBlocks(comp))
      {
        columns[comp].push_back(block.var);
        const auto jfe = kokkosSystem(block.sys).getFETypeID(block.var);
        for (const auto type : make_range(n_elem_types))
          layout.max_jdofs = std::max(layout.max_jdofs, assembly.getNumDofs(type, jfe));
      }
    requestElemCsrMaps(columns);
  }

  // The residual quadrature point sums of an element or side split into slices over the widest test
  // function set. The components share their finite element type.
  unsigned int max_idofs = 1;
  const auto ife = kokkosSystem(_kokkos_var.sys()).getFETypeID(_kokkos_var.var());
  for (const auto type : make_range(n_elem_types))
    max_idofs = std::max(max_idofs, assembly.getNumDofs(type, ife));

  // The term sets of the quadrature points come first. With a Jacobian contraction, each chunk then
  // has a stage loop over its plane writes and one over the entries, which read the planes.
  auto stage_items = [&](const TeamLaunch & launch)
  {
    std::vector<unsigned int> items{max_qps};
    if (!layout.max_jdofs)
      return items;
    return chunkedStageItems(
        max_qps,
        launch.qp_chunk,
        [&](const unsigned int n_chunk_qps, std::vector<unsigned int> & items)
        {
          items.insert(items.end(),
                       {n_chunk_qps * layout.max_jdofs, max_idofs * layout.max_jdofs});
        },
        std::move(items));
  };

  auto & tuner = elemThreadsLaunches(
      dispatcher, n_items, n_blocks, max_qps, layout, "The pointwise AD assembly", stage_items);
  layout.qp_chunk = tuner.launch().qp_chunk;
  layout.elem_threads = tuner.launch().elem_threads;
  layout.block_teams = tuner.launch().league_size / n_blocks;
  // The partial sums of the slices overwrite the scratch, which must hold one per thread
  layout.residual_slices =
      std::max(1u, std::min(layout.elem_threads, layout.elemReals()) / max_idofs);

  tuner.run([&](const TeamLaunch & launch) { dispatcher.parallelForTeams(launch); });
}

void
ResidualObject::dispatchDisplacementJacobian(const ThreadID n_items, const unsigned int max_qps)
{
  if (!n_items)
    return;

  constexpr auto max_tile = DisplacementScratchLayout::max_tile;
  if (!_displacement_jacobian_dispatchers[0])
    constexprFor<max_tile>(
        [&](auto t)
        {
          using Loop = DisplacementJacobianLoop<decltype(t)::value + 1>;
          _displacement_jacobian_dispatchers[t] = DispatcherRegistry::build<Loop>(this, type());
        });

  // Each nonlinear displacement component of the residual system that the coupling matrix couples
  // to the residual variable contributes a Jacobian block. The components of a multi-variable
  // object share their system and must share their displacement couplings, because the teams of
  // every variable component run the same displacement components.
  auto & ivar = const_cast<Variable &>(_kokkos_var);
  const auto & problem = ivar.mooseVar()->sys().feProblem();
  const auto residual_sys = _kokkos_var.sys();
  const auto & sys = kokkosSystem(residual_sys);
  const auto & disp = _deformation.displacements();
  const auto n_comps = _kokkos_var.components();

  // One dispatch assembles the components that share a finite element type, so that its
  // components share the shape functions of their columns
  std::map<unsigned int, std::vector<unsigned int>> classes;
  for (const auto c : make_range(disp.components()))
  {
    const auto * moose_var = const_cast<Variable &>(disp).mooseVar(c);
    if (disp.sys(c) != residual_sys || moose_var->kind() != Moose::VarKindType::VAR_SOLVER)
      continue;

    const auto coupled = problem.areCoupled(_kokkos_var.var(), disp.var(c), residual_sys);
    for (const auto comp : make_range(1u, n_comps))
      if (problem.areCoupled(_kokkos_var.var(comp), disp.var(c), residual_sys) != coupled)
        mooseError("For multi-variable kernels/BCs on the current configuration, all variables "
                   "should have the same coupling to the displacements.");
    if (coupled)
      classes[sys.getFETypeID(disp.var(c))].push_back(c);
  }

  const auto & assembly = kokkosAssembly();
  const auto ife = sys.getFETypeID(_kokkos_var.var());

  for (const auto & [jfe, components] : classes)
  {
    auto & layout = _displacement_layout;
    layout = DisplacementScratchLayout();
    layout.max_qps = max_qps;
    layout.max_idofs = 1;
    for (const auto type : make_range(kokkosMesh().getNumLocalElementTypes()))
      layout.max_idofs = std::max(layout.max_idofs, assembly.getNumDofs(type, ife));

    mooseAssert(components.size() <= DisplacementScratchLayout::max_components,
                "More displacement components than coordinate directions");
    layout.components = components.size();
    std::vector<unsigned int> columns;
    for (const auto s : index_range(components))
    {
      layout.component[s] = components[s];
      columns.push_back(disp.var(components[s]));
    }
    requestElemCsrMaps(std::vector<std::vector<unsigned int>>(n_comps, columns));

    // The tile size and the chunk are launch parameters of the tuner. Each tile size has its own
    // kernel, whose registers set its team size limit and resident teams, so the candidates of a
    // tile size come from its own dispatcher. The first dispatcher holds the tuner, whose key holds
    // the scratch reals of an element or side without chunks.
    layout.qp_chunk = max_qps;
    auto & tuner = _displacement_jacobian_dispatchers[0]->teamLaunchTuner(
        {n_items, n_comps, layout.threads(), layout.elemReals()});
    unsigned int max_jdofs = 1;
    for (const auto type : make_range(kokkosMesh().getNumLocalElementTypes()))
      max_jdofs = std::max(max_jdofs, assembly.getNumDofs(type, jfe));
    if (tuner.empty())
    {
      std::vector<TeamLaunch> launches;
      for (const auto t : make_range(max_tile))
      {
        const auto & dispatcher = *_displacement_jacobian_dispatchers[t];
        auto tile_candidates = [&](const DisplacementScratchLayout & chunked)
        {
          const auto [threads_per_elem, tile_launches] =
              elemThreadsCandidates(dispatcher, n_items, n_comps, chunked.threads(), chunked);
          std::vector<TeamLaunch> kept;
          for (auto launch : tile_launches)
            if (displacementTileCandidate(t + 1,
                                          threads_per_elem,
                                          launch.team_size,
                                          ResidualTeamPolicy::vector_length_max(),
                                          chunked.max_idofs,
                                          max_jdofs))
            {
              launch.variant = t;
              kept.push_back(launch);
            }
          return kept;
        };

        for (const auto & launch : qpChunkCandidates(
                 dispatcher, layout, "The displacement Jacobian assembly", tile_candidates))
          launches.push_back(launch);
      }
      setTeamCandidates(tuner, std::move(launches));
    }
    // Each chunk has a stage loop over the pairs of a quadrature point and a component, and one
    // over the tiles of entries of the kernel variant
    auto stage_items = [&](const TeamLaunch & launch)
    {
      const auto tile = launch.variant + 1;
      const auto n_tiles = (layout.max_idofs + tile - 1) / tile * ((max_jdofs + tile - 1) / tile);
      return chunkedStageItems(
          max_qps,
          launch.qp_chunk,
          [&](const unsigned int n_chunk_qps, std::vector<unsigned int> & items)
          { items.insert(items.end(), {n_chunk_qps * layout.components, n_tiles}); });
    };
    refineElemThreads(tuner,
                      [&](const TeamLaunch & launch) -> const DispatcherBase &
                      { return *_displacement_jacobian_dispatchers[launch.variant]; },
                      n_items,
                      n_comps,
                      layout,
                      stage_items);
    layout.qp_chunk = tuner.launch().qp_chunk;
    layout.elem_threads = tuner.launch().elem_threads;
    layout.block_teams = tuner.launch().league_size / n_comps;

    tuner.run([&](const TeamLaunch & launch)
              { _displacement_jacobian_dispatchers[launch.variant]->parallelForTeams(launch); });
  }
}

} // namespace Moose::Kokkos
