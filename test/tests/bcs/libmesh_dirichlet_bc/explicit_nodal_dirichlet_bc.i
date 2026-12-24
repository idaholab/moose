# The equation du/dt - div grad u = 1 with u = t + x prescribed on every boundary by a nodal
# Dirichlet boundary condition. This u satisfies the equation and is linear in x and t, so it is the
# exact solution. A first-order basis spans it, and each explicit stage is exact for a solution that
# is linear in time, so the L2 error should be zero to round-off.
#
# The boundary values change in time. A wrong boundary time or a lost coupling between the boundary
# and the interior would show up directly in the L2 error.

[Mesh]
  [square]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
  []
[]

[Variables]
  [u]
  []
[]

[Functions]
  [exact]
    type = ParsedFunction
    expression = 't + x'
  []
[]

[ICs]
  [u]
    type = FunctionIC
    variable = u
    function = exact
  []
[]

[Kernels]
  [td]
    type = TimeDerivative
    variable = u
  []
  [diff]
    type = Diffusion
    variable = u
  []
  [src]
    type = BodyForce
    variable = u
    value = 1
  []
[]

[BCs]
  [all]
    type = FunctionDirichletBC
    variable = u
    boundary = 'left right top bottom'
    function = exact
  []
[]

[Executioner]
  type = Transient
  num_steps = 100
  # Explicit Euler with a consistent bilinear mass matrix is stable for dt < h^2 / 12, about 0.005
  # for h = 0.25. The solution is linear in time, so it is exact for any stable dt.
  dt = 0.0025
  # The L2 error should be zero to round-off, so each stage solve needs a tolerance near round-off.
  # The default linear tolerance leaves errors above the CSVDiff zero cutoff in parallel, where the
  # preconditioner is weaker.
  l_tol = 1e-12
  [TimeIntegrator]
    type = ActuallyExplicitEuler
  []
[]

[Postprocessors]
  [avg_u]
    type = ElementAverageValue
    variable = u
  []
  [l2_err]
    type = ElementL2Error
    variable = u
    function = exact
  []
[]

[Outputs]
  [final]
    type = CSV
    execute_on = final
  []
[]
