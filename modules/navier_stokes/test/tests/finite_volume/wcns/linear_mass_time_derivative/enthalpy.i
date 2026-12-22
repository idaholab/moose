# Enthalpy form of heated_channel.i. The specific enthalpy h = cp T + h_ref carries an arbitrary
# reference h_ref, which a consistent discretization does not see: the storage term
# d(rho h)/dt + div(rho u h) differs from rho Dh/Dt by h (d(rho)/dt + div(rho u)), which vanishes
# only if the mass time derivative is included.

!include heated_channel.i

h_ref = 0

[Physics/NavierStokes/FluidHeatTransferSegregated/energy]
  solve_for_enthalpy = true
  initial_enthalpy = '${fparse cp * T_in + h_ref}'
[]

[FunctorMaterials]
  [h_from_p_T]
    type = ParsedFunctorMaterial
    property_name = 'h_from_p_T_functor'
    expression = '${cp} * T_fluid + ${h_ref}'
    functor_names = 'T_fluid'
  []
  [T_from_p_h]
    type = ParsedFunctorMaterial
    property_name = 'T_from_p_h_functor'
    expression = '(h - ${h_ref}) / ${cp}'
    functor_names = 'h'
  []
[]
