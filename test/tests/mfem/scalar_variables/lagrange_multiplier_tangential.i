# H(curl) problem curl curl u + u = f on the unit cube, with the tangential component of u set on
# all boundaries but the right one, R, on which n x curl u is set to lambda (n x g) by a Lagrange
# multiplier lambda prescribing the integral of the tangential component of u along n x g over R:
#   (curl u, curl v) + (u, v) + lambda (n x g, v)_R = (f, v),  (n x g, u)_R = -5,
# where g = (0, -1, 0), so that n x g = (0, 0, -1) on R. With f = (0, 0, 5 x), the solution is
# u = (0, 0, 5 x), with curl u = (0, -5, 0), so lambda = 5. This u lies in the lowest order Nedelec
# space, so the discrete solution is exact.

[Mesh]
  [gen]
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
  [HCurlFESpace]
    type = MFEMVectorFESpace
    fec_type = ND
    fec_order = FIRST
  []
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = HCurlFESpace
  []
  [lambda]
    type = MFEMGlobalScalarVariable
  []
[]

[Functions]
  [exact]
    type = ParsedVectorFunction
    expression_x = '0'
    expression_y = '0'
    expression_z = '5 * x'
  []
[]

[BCs]
  [tangential]
    type = MFEMVectorTangentialDirichletBC
    variable = u
    boundary = 'bottom front back left top'
    vector_coefficient = exact
  []
  [multiplier]
    type = MFEMGlobalScalarCouplingBC
    variable = u
    trial_variable = lambda
    boundary = right
    [LinearForm]
      type = MFEMVectorFEBoundaryTangentIntegratedBC
      vector_coefficient = '0 -1 0'
    []
  []
  [constraint]
    type = MFEMGlobalScalarCouplingBC
    variable = lambda
    trial_variable = u
    boundary = right
    [LinearForm]
      type = MFEMVectorFEBoundaryTangentIntegratedBC
      vector_coefficient = '0 -1 0'
    []
  []
[]

[Kernels]
  [curlcurl]
    type = MFEMCurlCurlKernel
    variable = u
  []
  [mass]
    type = MFEMVectorFEMassKernel
    variable = u
  []
  [source]
    type = MFEMVectorFEDomainLFKernel
    variable = u
    vector_coefficient = exact
  []
[]

[ScalarKernels]
  [prescribed_circulation]
    type = MFEMGlobalScalarSourceKernel
    variable = lambda
    coefficient = -5
  []
[]

[Solvers]
  [direct]
    type = MFEMMUMPS
    print_level = 0
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Postprocessors]
  [u_error]
    type = MFEMVectorL2Error
    variable = u
    function = exact
  []
  [lambda]
    type = MFEMGlobalScalarVariableValue
    variable = lambda
  []
[]

[Outputs]
  # The solution is exact, so this shares its output file and gold with the other exact cases
  file_base = lagrange_multiplier_exact_out
  csv = true
[]
