# Lake at rest on a block of an unstructured triangular mesh with the finite volume discretization.
#
# The shallow water variables live on block 0 only. Block 1 is a box of land inside the domain
# that carries no equations, with a wall on its coast. The limited linear reconstruction must not
# evaluate the variables on the land cells that neighbor the water cells at the coast.

eta0 = 1
amplitude = 0.1

[GlobalParams]
  hu = hu
  hv = hv
  bathymetry = b
  block = 0
[]

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 20
    ny = 20
    elem_type = TRI3
  []
  [land]
    type = SubdomainBoundingBoxGenerator
    input = gen
    bottom_left = '0.6 0.2 0'
    top_right = '0.9 0.5 0'
    block_id = 1
  []
  [coast]
    type = SideSetsBetweenSubdomainsGenerator
    input = land
    primary_block = 0
    paired_block = 1
    new_boundary = coast
  []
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

[AuxVariables]
  [b]
    type = MooseVariableFVReal
  []
  [eta]
    type = MooseVariableFVReal
  []
[]

[Functions]
  # bump placed off center so that it is not aligned with the mesh symmetry
  [b_fn]
    type = ParsedFunction
    expression = '${amplitude} * exp(-50 * ((x - 0.4)^2 + (y - 0.55)^2))'
  []
  [h_fn]
    type = ParsedFunction
    expression = 'max(${eta0} - b, 0)'
    symbol_names = 'b'
    symbol_values = 'b_fn'
  []
[]

[FVICs]
  [h]
    type = FVFunctionIC
    variable = h
    function = h_fn
  []
  [b]
    type = FVFunctionIC
    variable = b
    function = b_fn
  []
[]

[AuxKernels]
  # free surface elevation, set to the rest level in dry cells so that the extreme values below
  # measure the deviation over the wet cells only
  [eta]
    type = ParsedAux
    variable = eta
    coupled_variables = 'h b'
    expression = 'if(h > 1e-6, h + b, ${eta0})'
    execute_on = 'INITIAL TIMESTEP_END'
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
    limiter = venkatakrishnan
  []
[]

[FVBCs]
  [wall]
    type = SWEFVWallBC
    variable = h
    boundary = 'left right top bottom coast'
  []
[]

[Postprocessors]
  [eta_max]
    type = ElementExtremeValue
    variable = eta
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [eta_min]
    type = ElementExtremeValue
    variable = eta
    value_type = min
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [hu_max_abs]
    type = ElementExtremeFunctorValue
    functor = hu
    value_type = max_abs
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [hv_max_abs]
    type = ElementExtremeFunctorValue
    functor = hv
    value_type = max_abs
    execute_on = 'INITIAL TIMESTEP_END'
  []
[]

[Executioner]
  type = Transient
  # An explicit scheme advances the solution by the residual in every step, so a flux imbalance of
  # any size shows up in the momentum; an implicit solve would accept a small imbalance as
  # converged without updating the solution.
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # Courant number of about 0.2 for the wave speed sqrt(g eta0) = 3.1 and the triangle inradius
  # of 0.015
  dt = 0.001
  num_steps = 5
  nl_abs_tol = 1e-12
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Outputs]
  csv = true
  print_linear_residuals = false
[]
