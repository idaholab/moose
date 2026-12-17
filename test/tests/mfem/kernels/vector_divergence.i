# Projects the divergence of a known vector field u onto the scalar variable p by solving
# (p, q) + (k div(u), q) = 0 for all q, with k = -2. The field u = (x^2, y^2, z^2) / 2 lies in the
# second-order vector space and p = 2 div(u) = 2 (x + y + z) in the first-order scalar space, so
# the computed p is exact up to round-off.

[Mesh]
  [cube]
    type = MFEMGeneratedMeshGenerator
    dim = 3
    nx = 2
    ny = 2
    nz = 2
  []
[]

[Problem]
  type = MFEMProblem
[]

[FESpaces]
  [H1FESpace]
    type = MFEMScalarFESpace
    fec_type = H1
    fec_order = FIRST
  []
  [H1VectorFESpace]
    type = MFEMVectorFESpace
    fec_type = H1
    fec_order = SECOND
  []
[]

[Variables]
  [p]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[AuxVariables]
  [u]
    type = MFEMVariable
    fespace = H1VectorFESpace
  []
[]

[Functions]
  [u_exact]
    type = ParsedVectorFunction
    expression_x = 'x^2 / 2'
    expression_y = 'y^2 / 2'
    expression_z = 'z^2 / 2'
  []
  [p_exact]
    type = ParsedFunction
    expression = '2 * (x + y + z)'
  []
[]

[ICs]
  [u_ic]
    type = MFEMVectorIC
    variable = u
    vector_coefficient = u_exact
  []
[]

[Kernels]
  [mass]
    type = MFEMMassKernel
    variable = p
  []
  [divergence]
    type = MFEMVectorDivergenceKernel
    variable = p
    trial_variable = u
    coefficient = -2
  []
[]

[Solvers]
  [main]
    type = MFEMMUMPS
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Postprocessors]
  [p_error]
    type = MFEML2Error
    variable = p
    function = p_exact
  []
[]

[Outputs]
  [CSV]
    type = CSV
    file_base = OutputData/VectorDivergence
  []
[]
