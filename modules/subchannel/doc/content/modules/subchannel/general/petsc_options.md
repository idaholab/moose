# PETSc Options of the SCM Solvers

SCM sets up its PETSc solvers in code, and each solver then reads PETSc options, so the
defaults can be changed through these options. This page lists the solvers of each
[algorithm](subchannel_theory.md#scm-algorithms), their defaults, and the options prefix each one
reads.

## Options prefixes

All PETSc solvers read their options from one options database, which is filled from the input
file and the command line. An options prefix restricts a solver to the options that start with
it: the mass flow solver has the prefix `scm_mdot_`, so it reads `-scm_mdot_pc_type lu`, while the
other solvers ignore that option. Each SCM solver has its own prefix, so an option reaches only the solver it names.

The options are set in the `[Executioner]` block with
[!param](/Executioner/Steady/petsc_options),
[!param](/Executioner/Steady/petsc_options_iname), and
[!param](/Executioner/Steady/petsc_options_value):

```
[Executioner]
  type = Steady
  petsc_options = '-scm_monolithic_ksp_monitor'
  petsc_options_iname = '-scm_mdot_pc_type'
  petsc_options_value = 'lu'
[]
```

or on the command line after the input file, where they override the same options of the input
file:

```
subchannel-opt -i input.i -scm_mdot_pc_type lu -scm_monolithic_ksp_monitor
```

SCM applies its defaults before it reads the options, so an option overrides the corresponding
default.

## Solvers of each algorithm

[scm-petsc-algorithm-prefixes] lists the prefixes each solver algorithm uses. As a reminder, the solver algorithm is set by specifying
[!param](/Problem/TriSubChannel1PhaseProblem/implicit) and
[!param](/Problem/TriSubChannel1PhaseProblem/segregated).

!table id=scm-petsc-algorithm-prefixes caption=Options prefixes used by each SCM algorithm.
| Prefix | Axial-sweep segregated | Implicit-segregated | Monolithic |
| - | - | - | - |
| `scm_crossflow_` | yes | yes | no |
| `scm_mdot_` | no | yes | no |
| `scm_pressure_` | no | yes | no |
| `scm_monolithic_` | no | no | yes |
| `scm_enthalpy_` | no | yes | yes |

The axial-sweep algorithm marches mass flow, pressure, and enthalpy cell by cell, so it uses no
PETSc solver for them.

[scm-petsc-prefixes] lists the solver behind each prefix and its defaults.

!table id=scm-petsc-prefixes caption=Options prefixes of the SCM solvers and their defaults.
| Prefix | Solver | Defaults |
| - | - | - |
| `scm_crossflow_` | Crossflow SNES of the segregated algorithms | Newton with backtracking line search, JFNK with matrix-free GMRES, no preconditioner |
| `scm_mdot_` | Mass flow KSP of the implicit-segregated algorithm | GMRES, Jacobi preconditioner |
| `scm_pressure_` | Pressure KSP of the implicit-segregated algorithm | GMRES, Jacobi preconditioner |
| `scm_monolithic_` | Flow KSP of the monolithic algorithm | FGMRES, [!param](/Problem/TriSubChannel1PhaseProblem/monolithic_preconditioner) |
| `scm_enthalpy_` | Enthalpy KSP of the implicit algorithms | GMRES, Jacobi preconditioner |

### Segregated algorithms id=segregated-algorithms

In both segregated algorithms, the crossflow is the only nonlinear PETSc solve. The SNES applies
an inexact Newton method with a backtracking line search to the crossflow residual. Its Jacobian
is never formed: each linear Newton step is solved with GMRES and no preconditioner, and the action
of the Jacobian is approximated by finite differences of the residual (Jacobian-free
Newton-Krylov, JFNK).

The crossflow solver reads both nonlinear options, such as `-scm_crossflow_snes_rtol`, and the
options of the linear solve of each Newton step, such as `-scm_crossflow_ksp_rtol`. Because the
Jacobian exists only as a matrix-free operator, the choices are restricted:

- `-scm_crossflow_snes_type` can be `newtonls`, the default, or `ksponly`, which takes a single
  Newton step. The trust-region method `newtontr` needs the transpose of the Jacobian, which the
  matrix-free operator does not provide, and the Newton-free methods (`qn`, `ngmres`, `anderson`,
  `nrichardson`, `ncg`) are not supported.
- The linear Newton steps converge only with unrestarted GMRES. SCM sets a restart of 1000, above
  the iteration count of these solves, so GMRES never restarts; with a restart such as the PETSc
  default of 30 they do not converge. Changing `-scm_crossflow_ksp_type` resets the restart to 30,
  so `fgmres` also needs `-scm_crossflow_ksp_gmres_restart 1000`, and methods without a Krylov
  basis to keep, such as `bcgs`, are not suited to this Jacobian.
- `-scm_crossflow_pc_type` must stay `none`: there is no assembled matrix to factor, and the
  matrix-free operator does not provide the diagonal that `jacobi` needs.

In the axial-sweep algorithm, the residual evaluation marches downstream cell by cell. The
crossflow solver is the only PETSc solver. The latest crossflow iterate is used to update the
other flow variables: mass flow, pressure drop.

In the implicit-segregated algorithm, the mass flow and pressure solves are nested inside the
crossflow solve. Each evaluation of the crossflow residual first solves the mass equation for the
mass flow with the mass equation solver (`scm_mdot_`). It then evaluates the cell pressure drop
from the axial momentum equation at that mass flow, and solves for the pressure with that drop
using the pressure solver (`scm_pressure_`). These two solvers therefore run many times per
crossflow solve.

### Monolithic algorithm

Mass flow, pressure, and crossflow are solved together as one linear system per axial block, with
the monolithic solver (`scm_monolithic_` prefix). This solver is FGMRES, a Krylov method that
iterates on that linear system and applies the preconditioner set by
[!param](/Problem/TriSubChannel1PhaseProblem/monolithic_preconditioner) at every iteration.
FGMRES is used because it allows the preconditioner to change between iterations.

There is no Newton solve: each monolithic solve is one Picard step, a linear solve whose
coefficients are evaluated at the previous iterate. The axial momentum equation sees the
crossflow, and the lateral momentum equation the mass flow, only through such coefficients. The
advective flux and the friction factor use the previous mass flow, and the density, viscosity,
and turbulent crossflow come from the previous enthalpy and mass flow. The outer iterations
alternate the monolithic solve of mass, axial momentum, and crossflow with the enthalpy solve until
the lagged values converge; see [Monolithic algorithm](subchannel_theory.md#monolithic).

With the `fieldsplit_ilu` and `fieldsplit_lu` preconditioners, PETSc gives each split a prefix of
its own, listed in [scm-petsc-fieldsplit-prefixes]. With `fieldsplit_lu`, SCM sets the diagonal block of each split to an
exact factorization before reading its options, so for example
`-scm_monolithic_fieldsplit_0_pc_type ilu` replaces the factorization of the mass flow block. The
multiplicative field split omits the blocks above the diagonal, so even with exact factorizations
of the diagonal blocks it is not an exact inverse of the monolithic matrix.

!table id=scm-petsc-fieldsplit-prefixes caption=Options prefixes of the field splits of the monolithic solver.
| Prefix | Field |
| - | - |
| `scm_monolithic_fieldsplit_0_` | Mass flow |
| `scm_monolithic_fieldsplit_1_` | Pressure |
| `scm_monolithic_fieldsplit_2_` | Crossflow |

### Enthalpy

In both implicit algorithms, the enthalpy is solved after the flow solve of a block as a linear
system with the enthalpy solver (`scm_enthalpy_`).

## Useful options

Any PETSc option of a KSP, PC, or SNES can follow a prefix; the
[PETSc manual](https://petsc.org/release/manual/) documents them. The following are useful for
following and checking an SCM solve, shown with the `scm_monolithic_` prefix:

- `-scm_monolithic_ksp_monitor` prints the residual norm of every linear iteration.
- `-scm_monolithic_ksp_converged_reason` prints why each linear solve stopped. For the crossflow
  SNES, `-scm_crossflow_snes_converged_reason` does the same for the nonlinear solve.
- `-scm_monolithic_ksp_view` prints the solver and preconditioner actually used, which confirms
  that an option took effect.
- `-options_left` lists, at the end of the run, the options no solver read. An option with a
  misspelled prefix, or one that belongs to a solver the chosen algorithm does not use, appears
  there and has no effect.

## Common options

[scm-petsc-common-options] lists the options most often changed. Each follows the prefix of the
solver it applies to, for example `-scm_crossflow_snes_rtol` or `-scm_enthalpy_ksp_type`.

!table id=scm-petsc-common-options caption=Commonly used PETSc options of the SCM solvers.
| Purpose | Options |
| - | - |
| Follow the solve | `ksp_monitor`, `ksp_converged_reason`, `snes_monitor`, `snes_converged_reason` |
| Confirm the setup | `ksp_view`, `snes_view` |
| Linear tolerances | `ksp_rtol`, `ksp_atol`, `ksp_max_it` |
| Nonlinear tolerances of the crossflow solver | `snes_rtol`, `snes_atol`, `snes_max_it` |
| Line search of the crossflow solver | `snes_linesearch_type` (`bt`, `basic`, `l2`) |
| Krylov method | `ksp_type` (`gmres`, `fgmres`, `bcgs`), `ksp_gmres_restart` |
| Preconditioner | `pc_type` (`jacobi`, `ilu`, `lu`), `pc_factor_levels` |
| Field split of the monolithic solver | `fieldsplit_<n>_pc_type`, `fieldsplit_<n>_pc_factor_levels`, `fieldsplit_<n>_ksp_type` |

The linear tolerances and the restart length are also problem parameters:
[!param](/Problem/TriSubChannel1PhaseProblem/rtol),
[!param](/Problem/TriSubChannel1PhaseProblem/atol),
[!param](/Problem/TriSubChannel1PhaseProblem/maxit), and
[!param](/Problem/TriSubChannel1PhaseProblem/monolithic_gmres_restart). SCM applies them as
defaults, so a PETSc option of the same solver overrides them.

## Examples

Residual history and convergence reason of the monolithic solver, whose tolerances and restart are
set with the problem parameters above:

```
[Executioner]
  type = Steady
  petsc_options = '-scm_monolithic_ksp_monitor_true_residual -scm_monolithic_ksp_converged_reason'
[]
```

An exact factorization of the pressure split and ILU(1) on the crossflow split, with
`monolithic_preconditioner = fieldsplit_ilu`:

```
[Executioner]
  type = Steady
  petsc_options_iname = '-scm_monolithic_fieldsplit_1_pc_type -scm_monolithic_fieldsplit_2_pc_factor_levels'
  petsc_options_value = 'lu 1'
[]
```

Tolerance, iteration limit, and line search of the crossflow solver of the segregated algorithms,
and the tolerance of its linear Newton steps:

```
[Executioner]
  type = Steady
  petsc_options = '-scm_crossflow_snes_converged_reason'
  petsc_options_iname = '-scm_crossflow_snes_rtol -scm_crossflow_snes_max_it -scm_crossflow_snes_linesearch_type -scm_crossflow_ksp_rtol'
  petsc_options_value = '1e-8 50 basic 1e-6'
[]
```

Krylov solvers and preconditioners of the mass flow, pressure, and enthalpy solves of the
implicit-segregated algorithm:

```
[Executioner]
  type = Transient
  petsc_options_iname = '-scm_mdot_ksp_type -scm_mdot_pc_type -scm_pressure_ksp_type -scm_pressure_pc_type -scm_enthalpy_ksp_type -scm_enthalpy_pc_type'
  petsc_options_value = 'bcgs ilu gmres lu bcgs ilu'
[]
```

## Known Limitations

- The crossflow Jacobian is matrix-free, which restricts the nonlinear method, the Krylov
  method, and the preconditioner of the crossflow solver; see
  [Segregated algorithms](#segregated-algorithms).
- The monolithic matrix is a nested PETSc matrix (MATNEST). Of PETSc's LU solvers, only MUMPS
  factors it directly; SuperLU_DIST, STRUMPACK, and PETSc's own LU reject it. With
  `monolithic_preconditioner = lu`, `-scm_monolithic_pc_factor_mat_solver_type` therefore cannot
  select another solver.
- `-log_view` is read when PETSc is initialized, before the input file, so it can only be passed
  on the command line.
