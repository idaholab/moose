# A magnetic vector potential A on the unit square, with natural boundary conditions, driven by a
# coil whose current density per unit current is j0 = (1, 0). The coil current I obeys a circuit
# equation with inductance L, resistance R, a capacitor of capacitance C holding the charge Q,
# source voltage V(t), and terms coupling it to the field with factors k, m and p:
#   (dA/dt, w) + (curl A, curl w) - I (j0, w) - p dI/dt (j0, w) = 0,
#   L dI/dt + R I + k (j0, dA/dt) + m (j0, A) + Q / C = V(t),
#   dQ/dt - I = 0.
# A = a(t) j0 stays uniform, with da/dt = I + p dI/dt, so the backward Euler solution satisfies
#   a_{n+1} = a_n + dt I_{n+1} + p (I_{n+1} - I_n),
#   L (I_{n+1} - I_n) / dt + R I_{n+1} + k (a_{n+1} - a_n) / dt + m a_{n+1} + Q_{n+1} / C
#     = V(t_{n+1}),
#   Q_{n+1} = Q_n + dt I_{n+1},
# from a_0 = 0 and the initial conditions on I and Q, and (A, A) = a^2.

L = 1
R = 1
C = 2
k = 1
m = 0.5
p = 0.5

[Mesh]
  [gen]
    type = MFEMGeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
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
  [A]
    type = MFEMVariable
    fespace = HCurlFESpace
  []
  [I]
    type = MFEMGlobalScalarVariable
    initial_condition = 1
    time_derivative = I_dot
  []
  [Q]
    family = SCALAR
    order = FIRST
    initial_condition = 0.5
  []
[]

[Functions]
  [voltage]
    type = ParsedFunction
    expression = '2 * t'
  []
[]

[Kernels]
  [dA_dt]
    type = MFEMTimeDerivativeVectorFEMassKernel
    variable = A
  []
  [curl_curl]
    type = MFEMCurlCurlKernel
    variable = A
  []
  [coil_current]
    type = MFEMGlobalScalarCouplingKernel
    variable = A
    trial_variable = I
    [LinearForm]
      type = MFEMVectorFEDomainLFKernel
      vector_coefficient = '-1 0'
    []
  []
  [coil_current_rate]
    type = MFEMGlobalScalarCouplingKernel
    variable = A
    trial_variable = I_dot
    [LinearForm]
      type = MFEMVectorFEDomainLFKernel
      vector_coefficient = '${fparse -p} 0'
    []
  []
  [emf]
    type = MFEMGlobalScalarCouplingKernel
    variable = I
    trial_variable = dA_dt
    [LinearForm]
      type = MFEMVectorFEDomainLFKernel
      vector_coefficient = '${k} 0'
    []
  []
  [flux]
    type = MFEMGlobalScalarCouplingKernel
    variable = I
    trial_variable = A
    [LinearForm]
      type = MFEMVectorFEDomainLFKernel
      vector_coefficient = '${m} 0'
    []
  []
[]

[ScalarKernels]
  [inductance]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = I
    coefficient = ${L}
  []
  [resistance]
    type = MFEMGlobalScalarMassKernel
    variable = I
    coefficient = ${R}
  []
  [capacitor_voltage]
    type = MFEMGlobalScalarMassKernel
    variable = I
    trial_variable = Q
    coefficient = ${fparse 1 / C}
  []
  [voltage]
    type = MFEMGlobalScalarSourceKernel
    variable = I
    coefficient = voltage
  []
  [charge_rate]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = Q
  []
  [charging_current]
    type = MFEMGlobalScalarMassKernel
    variable = Q
    trial_variable = I
    coefficient = -1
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
  [I]
    type = MFEMGlobalScalarVariableValue
    variable = I
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [I_dot]
    type = MFEMGlobalScalarVariableValue
    variable = I_dot
  []
  [Q]
    type = MFEMGlobalScalarVariableValue
    variable = Q
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [A_squared]
    type = MFEMVectorFEInnerProductIntegralPostprocessor
    primal_variable = A
    dual_variable = A
  []
[]

[Outputs]
  csv = true
[]
