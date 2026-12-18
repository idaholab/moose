# Diffusion on two disjoint lines. Line 1 carries u, with u = 1 at x = 0. Line 2 carries v, with
# v = 3 at x = 2.01. The kinematic constraint ties v at the left end of line 2 (node 4) to
# w * u at the right end of line 1 (node 0), with w = 2.
#
# Both lines have unit length, so u = 1 + a x and v(1.01) = c. The constraint gives c = w (1 + a).
# The residual of node 4 moves to node 0 with weight w, so the flux balance is a + w (c - 3) = 0.
# This gives a = (3 w - w^2) / (1 + w^2) = 0.4, so u(1) = 1.4 and v(1.01) = 2.8.
#
# The variables have different scaling factors; the purpose of this test is to ensure that doesn't
# affect the solution

[Mesh]
  file = 2-lines.e
  allow_renumbering = false
[]

[Variables]
  [u]
    block = 1
    scaling = 0.1
  []
  [v]
    block = 2
    scaling = 10
  []
[]

[Kernels]
  [diff_u]
    type = Diffusion
    variable = u
    block = 1
  []
  [diff_v]
    type = Diffusion
    variable = v
    block = 2
  []
[]

[BCs]
  [left_u]
    type = DirichletBC
    variable = u
    boundary = 1
    value = 1
  []
  [right_v]
    type = DirichletBC
    variable = v
    boundary = 4
    value = 3
  []
[]

[Constraints]
  [c1]
    type = LinearNodalConstraint
    variable = u
    variable_secondary = v
    primary = 0
    secondary_node_ids = 4
    formulation = kinematic
    penalty = 1
    weights = 2
  []
[]

[Postprocessors]
  [u_primary]
    type = NodalVariableValue
    variable = u
    nodeid = 0
  []
  [v_secondary]
    type = NodalVariableValue
    variable = v
    nodeid = 4
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]

[Outputs]
  csv = true
[]
