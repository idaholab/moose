# ExternalProblem

Intermediate class that should be used as an extension point (inheritance) for externally
coupled codes (MOOSE-Wrapped Apps). The external coupling interface should override the
"solve" method along with a method for testing convergence of the last solve.

More information on using the `ExternalProblem` for wrapping applications may be found
in the [application development documentation](application_development/moose_wrapped_apps.md optional=True).

## PETSc options

The PETSc options set in the `[Executioner]` block with `petsc_options`, `petsc_options_iname`,
and `petsc_options_value` are inserted into the PETSc options database of the application at its
first external solve, together with the options passed on the command line, and that database is
active during every external solve, so an external solver that reads PETSc options sees them. Only the options the user sets are inserted; the options MOOSE derives
for its own nonlinear solve, such as those of the `solve_type`, are not. An external solver that
reads PETSc options only while it is constructed, before the first solve, sees the command-line
options alone.

## Examples

- External Petsc Application


The [ExternalPetscProblem](modules/external_petsc_solver/doc/content/source/ExternalPETScProblem.md optional=True)
inherits from the `ExternalProblem` to run a pure PETSc solver. It is also able to sync the PETSc solutions
to MOOSE variables.

- Cardinal


[Cardinal](https://github.com/neams-th-coe/cardinal) is an open source coupling of MOOSE with the Monte Carlo
code [OpenMC](https://github.com/openmc-dev/openmc) and the spectral element CFD code
[NekRS](https://github.com/Nek5000/nekRS), which are both
external solvers and not MOOSE-based applications.
The `ExternalProblem` is used to order the solves and custom transfers were implemented to
pass fields between each application.


!bibtex bibliography
