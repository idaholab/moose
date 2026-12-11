# Global scalar variables r and s, from r = s = 0, obeying equations whose coefficients and sources
# are functions of time:
#   (1 + t) dr/dt = 1 + t,
#   (1 + t) s = t (1 + t).
# Evaluating the functions at the end of each timestep, as MFEM coefficients are, the backward
# Euler solution is r = s = t at every timestep. Evaluating them at its start would instead give
# s = t - dt.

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
  [r]
    type = MFEMGlobalScalarVariable
  []
  [s]
    type = MFEMGlobalScalarVariable
  []
[]

[Functions]
  [k]
    type = ParsedFunction
    expression = '1 + t'
  []
[]

[ScalarKernels]
  [r_rate]
    type = MFEMGlobalScalarTimeDerivativeMassKernel
    variable = r
    # A parsed expression in place of a function name
    coefficient = '1 + t'
  []
  [r_source]
    type = MFEMGlobalScalarSourceKernel
    variable = r
    function = '1 + t'
  []
  [s_mass]
    type = MFEMGlobalScalarMassKernel
    variable = s
    coefficient = k
  []
  [s_source]
    type = MFEMGlobalScalarSourceKernel
    variable = s
    function = 't * (1 + t)'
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
  end_time = 0.3
[]

[Postprocessors]
  [r]
    type = MFEMGlobalScalarVariableValue
    variable = r
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [s]
    type = MFEMGlobalScalarVariableValue
    variable = s
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Outputs]
  csv = true
[]
