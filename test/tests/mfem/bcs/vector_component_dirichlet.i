# Uniaxial tension test on a single unit cube element (ref-cube.mesh).
# Boundaries: 1 (z=0), 2 (y=0), 3 (x=1), 4 (y=1), 5 (x=0), 6 (z=1).
# With lambda = 1, mu = 1: E = 2.5, nu = 0.25.
# Applying traction t_z = 0.25 on z=1 gives exact linear displacement:
#   u = (-0.025 * x, -0.025 * y, 0.1 * z), ||u||_L2 = sqrt(0.00375).

[Mesh]
  type = MFEMFileMesh
  file = ../mesh/ref-cube.mesh
[]

[Problem]
  type = MFEMProblem
[]

[FESpaces]
  [H1FESpace]
    type = MFEMVectorFESpace
    fec_type = H1
    fec_order = FIRST
    range_dim = 3
    ordering = "vdim"
  []
[]

[Variables]
  [displacement]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[Functions]
  [exact_displacement]
    type = ParsedVectorFunction
    expression_x = '-0.025 * x'
    expression_y = '-0.025 * y'
    expression_z = '0.1 * z'
  []
[]

[BCs]
  [fix_x]
    type = MFEMVectorComponentDirichletBC
    variable = displacement
    boundary = '5'
    component = 0
    coefficient = '0.0'
  []
  [fix_y]
    type = MFEMVectorComponentDirichletBC
    variable = displacement
    boundary = '2'
    component = 1
    coefficient = '0.0'
  []
  [fix_z]
    type = MFEMVectorComponentDirichletBC
    variable = displacement
    boundary = '1'
    component = 2
    coefficient = '0.0'
  []
  [pull]
    type = MFEMVectorBoundaryIntegratedBC
    variable = displacement
    boundary = '6'
    vector_coefficient = '0.0 0.0 0.25'
  []
[]

[FunctorMaterials]
  [Elastic]
    type = MFEMGenericFunctorMaterial
    prop_names = 'lambda mu'
    prop_values = '1.0 1.0'
  []
[]

[Kernels]
  [elasticity]
    type = MFEMLinearElasticityKernel
    variable = displacement
    lambda = lambda
    mu = mu
  []
[]

[Solvers]
  [boomeramg]
    type = MFEMHypreBoomerAMG
  []
  [main]
    type = MFEMHyprePCG
    preconditioner = boomeramg
    l_max_its = 1000
    l_tol = 1e-12
    l_abs_tol = 0.0
    print_level = 2
  []
[]

[Executioner]
  type = MFEMSteady
  device = "cpu"
[]

[Postprocessors]
  [displacement_l2_norm]
    type = MFEMVectorL2Error
    variable = displacement
    function = '0 0 0'
  []
  [displacement_l2_error]
    type = MFEMVectorL2Error
    variable = displacement
    function = exact_displacement
  []
[]

[Outputs]
  [CSV]
    type = CSV
    file_base = OutputData/VectorComponentDirichlet
  []
[]
