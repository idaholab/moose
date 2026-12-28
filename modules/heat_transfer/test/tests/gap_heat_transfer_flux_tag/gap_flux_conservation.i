# Measuring the heat flux a ThermalContact block imposes, by reading it out of a tagged residual
# vector, and checking what that flux does and does not conserve.
#
# Two unit squares meeting at x = 1, meshed 2x2 on the left and 3x3 on the right, combined without
# stitching so the interface is non-conformal and the two sides keep their own nodes, then sheared
# at the top so the interface is neither planar nor coincident. Heat is generated in the left block
# and leaves through a convective boundary on the far right, so every watt released has to cross the
# gap and the whole energy balance is pinned by quantities that are known or directly measured.
#
# 'extra_vector_tags' is what makes the interface flux measurable at all. On the [ThermalContact]
# block the action forwards it to the objects it builds; their residual contributions accumulate in
# the 'interface_flux' vector, TagVectorAux reads that vector back onto a nodal auxiliary variable,
# and summing it over each interface sideset gives the flux the model actually applied. That is not
# the same as a flux recovered from a one-sided temperature gradient, which carries the error of the
# gradient reconstruction and so cannot be compared against zero.
#
# The point of the asymmetry is that it makes the distinction matter. On a planar interface the two
# measured fluxes are equal and opposite to eleven digits. Here they are not, and the surplus is real
# energy created at the interface - see the note on 'flux_gap_imbalance' below, which also records
# the cases that isolate what causes it. The geometry is deliberately arranged so that the two
# surfaces trace the same curve, with the same length, coincident to machine precision, leaving the
# mismatch between their face partitions as the only difference between them. A test that only ever
# ran on a flat interface would report conservation the formulation does not have.

k_left = 10
k_right = 20
# How far left the top row of nodes is dragged, which is what makes the interface asymmetric [m]
top_shift = 0.1
# Height of the left block's interior interface node. At 1/2, where the 2x2 mesh puts it, the two
# surfaces have different lengths. Raising it to 2/3 makes the lengths equal.
left_kink_y = '${fparse 2.0 / 3.0}'
# Volumetric heat source in the left block [W/m^3]. The total it releases is measured from the mesh
# by the 'total_source' postprocessor rather than assumed: the shear leaves the block's area alone,
# but raising the interface node does not, because the element above it is bounded by a slanted top
# edge and so does not give back exactly what the element below it gains.
source = 1000
gap_conductance = 500
T_coolant = 300
htc = 100

[Mesh]
  # Each half is generated on its own, with prefixed boundary names and offset boundary ids so the
  # two sets do not collide. The interface is therefore 'left_right' (the x = 1 face of the left
  # block) against 'right_left' (the x = 1 face of the right block).
  [left_block]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 2
    xmin = 0
    xmax = 1
    subdomain_ids = '1'
    subdomain_name = 'left'
    boundary_name_prefix = 'left'
    boundary_id_offset = 0
  []
  [right_block]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 3
    ny = 3
    xmin = 1
    xmax = 2
    subdomain_ids = '2'
    subdomain_name = 'right'
    boundary_name_prefix = 'right'
    boundary_id_offset = 10
  []
  # Concatenate rather than stitch, so the two interface surfaces keep separate nodes, which is what
  # the gap model needs. 2x2 against 3x3 also means no node on one side lands on a node of the
  # other, so the projection in GapHeatTransfer is exercised rather than bypassed.
  [combine]
    type = CombinerGenerator
    inputs = 'left_block right_block'
  []
  # Drag the top row of nodes, on both blocks, to the left, so the interface is no longer planar:
  # it runs from (1, 0) up to (${fparse 1 - top_shift}, 1) with a kink in it. Both blocks are sheared
  # by the same function of y, so this alone does not pull the two surfaces apart.
  #
  # 'gap_conductance' is a constant, so the flux the model imposes does not depend on the geometric
  # gap it finds, and nothing here should disturb the balance being measured.
  [skew_top]
    type = ParsedNodeTransformGenerator
    input = combine
    x_function = 'if(y > 1 - 1e-6, x - ${top_shift}, x)'
  []
  # Raise the one interface node the left block has between its ends, from y = 1/2 to
  # y = ${left_kink_y}, which is where the right block's upper interior interface node sits. The two
  # surfaces then trace exactly the same curve - the right block's remaining interior node, at
  # y = 1/3, lies on the left block's lower segment - with the same arc length and no measurable
  # separation. All that is left between them is how they are cut into faces: two on the left
  # against three on the right. That removes both arc length and non-coincidence as explanations
  # for the imbalance the postprocessors below report.
  #
  # The condition picks out a single node. After the shear the only nodes left at x = 1 are the two
  # interface ends plus the interior nodes, at y = 1/2 on the left and y = 1/3, 2/3 on the right, so
  # x = 1 together with y = 1/2 matches the left interior node and nothing else.
  [raise_left_kink]
    type = ParsedNodeTransformGenerator
    input = skew_top
    y_function = 'if(abs(x - 1) < 1e-6 & abs(y - 0.5) < 1e-6, ${left_kink_y}, y)'
  []
[]

[Variables]
  [temperature]
    initial_condition = 300
  []
[]

[Kernels]
  [conduction]
    type = ADHeatConduction
    variable = temperature
  []
  [source]
    type = ADBodyForce
    variable = temperature
    block = 'left'
    value = ${source}
  []
[]

[BCs]
  # The only way out of the model. Every other outer boundary is left insulated, so the gap carries
  # the entire source.
  # The only non-insulated outer boundary, so this carries away everything that crosses the gap.
  # It is tagged as well, which makes the energy accounting independent of any assumption about
  # which residual balances what: the source is known exactly, the heat the gap takes out of the
  # left block and puts into the right block is measured on each surface, and the heat actually
  # leaving the model is measured here.
  [coolant]
    type = ADConvectiveHeatFluxBC
    variable = temperature
    boundary = 'right_right'
    T_infinity_functor = ${T_coolant}
    heat_transfer_coefficient_functor = ${htc}
    extra_vector_tags = 'coolant_flux'
  []
[]

[ThermalContact]
  [gap]
    type = GapHeatTransfer
    variable = temperature
    primary = 'right_left'
    secondary = 'left_right'
    gap_conductance = ${gap_conductance}
    quadrature = true
    extra_vector_tags = 'interface_flux'
  []
[]

[Materials]
  [k_left]
    type = ADGenericConstantMaterial
    block = 'left'
    prop_names = thermal_conductivity
    prop_values = ${k_left}
  []
  [k_right]
    type = ADGenericConstantMaterial
    block = 'right'
    prop_names = thermal_conductivity
    prop_values = ${k_right}
  []
[]

[Problem]
  extra_tag_vectors = 'interface_flux coolant_flux'
[]

[AuxVariables]
  [flux_interface]
  []
  [flux_coolant]
  []
[]

[AuxKernels]
  [flux_interface]
    type = TagVectorAux
    variable = flux_interface
    v = temperature
    vector_tag = 'interface_flux'
  []
  [flux_coolant]
    type = TagVectorAux
    variable = flux_coolant
    v = temperature
    vector_tag = 'coolant_flux'
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
  nl_rel_tol = 1e-12
  nl_abs_tol = 1e-12
[]

[Postprocessors]
  # Flux the gap model imposed on each side of the interface, taken from the residuals it
  # contributed rather than from a recovered temperature gradient.
  [flux_gap_left_side]
    type = NodalSum
    variable = flux_interface
    boundary = 'left_right'
  []
  [flux_gap_right_side]
    type = NodalSum
    variable = flux_interface
    boundary = 'right_left'
  []
  # Heat actually leaving the model, measured the same way.
  [flux_coolant_total]
    type = NodalSum
    variable = flux_coolant
    boundary = 'right_right'
  []

  # The energy accounting. 'flux_gap_source_mismatch' reads zero to solver tolerance in every case:
  # the left block's only outlet is the gap, so the flux extracted there is the whole source.
  #
  # 'flux_gap_imbalance' is the quantity this geometry exists to expose, and it does NOT read zero.
  # With 'quadrature = true' the action builds an independent boundary condition on each surface, and
  # each one integrates h * (T_self - T_paired) over its own faces, with its own quadrature, against
  # its own projection of the opposite side's temperature trace. Those two integrals cancel only if
  # both are evaluated exactly. Here they are not, and the surplus is energy the interface creates
  # from nothing; 'flux_coolant_total' confirms it genuinely leaves the model rather than being
  # mismeasured here.
  #
  # The cause is not the surfaces being different curves, and not their arc lengths differing. With
  # 'left_kink_y' at ${left_kink_y} the left surface runs (1, 0) -> (1, ${left_kink_y}) ->
  # (${fparse 1 - top_shift}, 1) and the right surface traces the identical curve, its extra node at
  # y = 1/3 sitting on the first segment: same length, and coincident to within 6e-17 of penetration.
  # The imbalance survives that. What it does not survive is either side of the following pair:
  #
  #   - a planar interface ('top_shift=0'), mismatched partitions         -> imbalance ~ 1e-11
  #   - a non-planar interface, matching partitions ('left_block/ny=3')    -> imbalance ~ 1e-11
  #   - a non-planar interface, mismatched partitions (this input)         -> imbalance ~ 2.5 W
  #
  # So it takes both a non-planar interface and two different face partitions of it. Neither alone
  # does anything. Dropping 'left_kink_y' back to 0.5 additionally pulls the surfaces apart, which
  # does not introduce the error but multiplies it by about ten, to ~27 W.
  #
  # Heat released in the left block, integrated over whatever geometry the generators produced, so
  # that moving nodes around cannot silently invalidate the balance below.
  [total_source]
    type = ElementIntegralFunctorPostprocessor
    functor = ${source}
    block = 'left'
    execute_on = 'INITIAL TIMESTEP_END'
  []
  [flux_gap_imbalance]
    type = ParsedPostprocessor
    expression = 'left + right'
    pp_names = 'flux_gap_left_side flux_gap_right_side'
    pp_symbols = 'left right'
  []
  [flux_gap_source_mismatch]
    type = ParsedPostprocessor
    expression = 'abs(left) - src'
    pp_names = 'flux_gap_left_side total_source'
    pp_symbols = 'left src'
  []
  # Energy the model as a whole fails to conserve: what leaves through the coolant against what was
  # generated. Equal to 'flux_gap_imbalance' up to sign, from two independent measurements.
  [energy_balance_error]
    type = ParsedPostprocessor
    expression = 'out - src'
    pp_names = 'flux_coolant_total total_source'
    pp_symbols = 'out src'
  []
  # Temperatures, so the test also pins the answer and not only its conservation.
  [T_left_max]
    type = ElementExtremeValue
    variable = temperature
    block = 'left'
  []
  [T_left_interface]
    type = SideAverageValue
    variable = temperature
    boundary = 'left_right'
  []
  [T_right_interface]
    type = SideAverageValue
    variable = temperature
    boundary = 'right_left'
  []
[]

[Outputs]
  csv = true
[]
