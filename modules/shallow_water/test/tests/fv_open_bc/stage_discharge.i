# Channel over a flat bed that starts at rest with depth 1. A discharge per unit width q enters
# through the left boundary and the stage is held at the initial free surface elevation on the
# right boundary. The flow approaches the steady state hu = q with a uniform depth.

g = 9.81
q = 0.5
stage = 1

[GlobalParams]
  hu = hu
  hv = hv
  gravity = ${g}
[]

[Mesh]
  type = GeneratedMesh
  dim = 1
  nx = 20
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

[FVICs]
  [h]
    type = FVConstantIC
    variable = h
    value = ${stage}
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
  [inflow]
    type = SWEFVStageDischargeBC
    variable = h
    boundary = left
    discharge = ${q}
  []
  [outflow]
    type = SWEFVStageDischargeBC
    variable = h
    boundary = right
    stage = ${stage}
  []
[]

[Postprocessors]
  [hu_avg]
    type = ElementAverageValue
    variable = hu
  []
  [h_avg]
    type = ElementAverageValue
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
  dt = 0.05
  end_time = 5
  nl_abs_tol = 1e-10
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
  execute_on = FINAL
  print_linear_residuals = false
[]
