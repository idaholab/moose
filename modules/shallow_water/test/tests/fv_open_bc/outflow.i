# Dam break over a flat bed with a wall on the left and a transmissive boundary on the right.
# The dam at x = 0.5 separates still water of depth 1 (left) and 0.5 (right). The shock travels
# right at about 2.96 and leaves through the right boundary at t = 0.17, after which the water
# volume in the domain decreases.

g = 9.81

[GlobalParams]
  hu = hu
  hv = hv
  gravity = ${g}
[]

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 50
[]

[Variables]
  [h]
    type = MooseVariableFVReal
  []
  [hu]
    type = MooseVariableFVReal
  []
  [hv]
    type = MooseVariableFVReal
  []
[]

[Functions]
  [h_fn]
    type = ParsedFunction
    expression = 'if(x < 0.5, 1, 0.5)'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_fn
  []
[]

[FVKernels]
  [time_h]
    type = FVTimeKernel
    variable = h
  []
  [time_hu]
    type = FVTimeKernel
    variable = hu
  []
  [time_hv]
    type = FVTimeKernel
    variable = hv
  []
  [flux]
    type = SWEFVFluxKernel
    variable = h
  []
[]

[FVBCs]
  [wall]
    type = SWEFVWallBC
    variable = h
    boundary = left
  []
  [outflow]
    type = SWEFVOutflowBC
    variable = h
    boundary = right
  []
[]

[Postprocessors]
  [volume]
    type = ElementIntegralVariablePostprocessor
    variable = h
  []
  [h_max]
    type = ElementExtremeValue
    variable = h
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  dt = 0.005
  end_time = 0.4
  nl_abs_tol = 1e-10
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
  execute_on = FINAL
  print_linear_residuals = false
[]
