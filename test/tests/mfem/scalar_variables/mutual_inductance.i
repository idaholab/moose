# Two coils with self inductances L1 and L2, coupled by the mutual inductance M, carry currents I1
# and I2 obeying
#   L1 dI1/dt + M dI2/dt + R1 I1 = V,
#   M dI1/dt + L2 dI2/dt + R2 I2 = 0,
# from I1 = I2 = 0. Only the first coil is driven by the source voltage V, so the second carries
# current only through the mutual inductance. The backward Euler solution satisfies
#   (L1 / dt + R1) I1_{n+1} + M / dt I2_{n+1} = V + (L1 I1_n + M I2_n) / dt,
#   M / dt I1_{n+1} + (L2 / dt + R2) I2_{n+1} = (M I1_n + L2 I2_n) / dt.

L1 = 1
L2 = 2
# M^2 < L1 L2, as the inductance matrix of physical coils is positive definite
M = 0.5
R1 = 1
R2 = 2
V = 1

# MFEM problems require a mesh, although this one has no field variables
[Mesh]
  [gen]
    type = MFEMGeneratedMeshGenerator
    dim = 2
    nx = 1
    ny = 1
  []
[]

[Problem]
  type = MFEMProblem
[]

[Variables]
  [I1]
    type = MFEMGlobalScalarVariable
  []
  [I2]
    type = MFEMGlobalScalarVariable
  []
[]

[ScalarKernels]
  [self_inductance_1]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = I1
    coefficient = ${L1}
  []
  [mutual_inductance_1]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = I1
    trial_variable = I2
    coefficient = ${M}
  []
  [resistance_1]
    type = MFEMGlobalScalarMassKernel
    variable = I1
    coefficient = ${R1}
  []
  [voltage]
    type = MFEMGlobalScalarSourceKernel
    variable = I1
    # A number in place of a function name
    function = ${V}
  []
  [self_inductance_2]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = I2
    coefficient = ${L2}
  []
  [mutual_inductance_2]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = I2
    trial_variable = I1
    coefficient = ${M}
  []
  [resistance_2]
    type = MFEMGlobalScalarMassKernel
    variable = I2
    coefficient = ${R2}
  []
[]

[Solvers]
  [direct]
    type = MFEMMUMPS
    print_level = 0
  []
[]

[Executioner]
  type = MFEMTransient
  device = cpu
  dt = 0.1
  end_time = 0.5
[]

[Postprocessors]
  [I1]
    type = MFEMGlobalScalarVariableValue
    variable = I1
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [I2]
    type = MFEMGlobalScalarVariableValue
    variable = I2
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  csv = true
[]
