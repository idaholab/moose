# Testing the Jacobian of PorousFlowVinsomeWesterveldHeatExchange in a thermo-hydro situation.
# The temperature varies in space so that the heat content of the matrix, and its derivative with
# respect to temperature, differ between the nodes.
[GlobalParams]
  PorousFlowDictator = dictator
[]

[Mesh]
  [gmg]
    type = GeneratedMeshGenerator
    dim = 3
  []
[]

[Variables]
  [pp]
    initial_condition = 1
  []
  [T]
  []
[]

[ICs]
  [T]
    type = FunctionIC
    variable = T
    function = '2 + x + y * z'
  []
[]

[PorousFlowFullySaturated]
  coupling_type = ThermoHydro
  fp = simple_fluid
  porepressure = pp
  temperature = T
[]

[Kernels]
  [heat_from_matrix]
    type = PorousFlowVinsomeWesterveldHeatExchange
    variable = T
    matrix_volumetric_heat_capacity = 0.7
    number_of_faces = 2
  []
[]

[FluidProperties]
  [simple_fluid]
    type = SimpleFluidProperties
  []
[]

[Materials]
  [porosity]
    type = PorousFlowPorosityVinsomeWesterveld
    porosity_ref = 0.5
    thermal_opening_coeff = 0.3
    matrix_thermal_diffusivity = 0.1
    matrix_reference_temperature = 5.0
  []
  [perm]
    type = PorousFlowPermeabilityConst
    permeability = '1 0 0  0 1 0  0 0 1'
  []
  [matrix_energy]
    type = PorousFlowMatrixInternalEnergy
    density = 0.5
    specific_heat_capacity = 0.6
  []
  [thermal_conductivity]
    type = PorousFlowThermalConductivityIdeal
    dry_thermal_conductivity = '0.2 0 0  0 0.2 0  0 0 0.2'
  []
[]

[Preconditioning]
  [andy]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  num_steps = 1
[]
