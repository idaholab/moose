# Stored derivatives of a Kokkos AD material property k = k0 + a T^2 + b S + g . x whose declaration
# lists its inputs. Listing S ahead of T stores dk/dS at index 0 and dk/dT at index 1, so that each
# stored derivative matches its analytic value: dk/dS = b and dk/dT = 2 a T.

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 4
  ny = 4
  xmin = 1
  xmax = 2
[]

[Variables]
  [T]
    [InitialCondition]
      type = FunctionIC
      function = '1 + x * y'
    []
  []
  [S]
    [InitialCondition]
      type = FunctionIC
      function = 'x - y'
    []
  []
[]

[Kernels]
  [T]
    type = KokkosDiffusion
    variable = T
  []
  [S]
    type = KokkosDiffusion
    variable = S
  []
[]

[Materials]
  [k]
    type = KokkosADQuadraticMaterial
    T = T
    S = S
    k0 = 2
    a = 0.5
    b = 1.5
    g = '0.3 -0.7 0'
    listed_inputs = 'S T'
    property_name = k
  []
  [dk_dS]
    type = KokkosADDerivativeSlotMaterial
    ad_property = k
    slot = 0
    property_name = dk_dS
  []
  [dk_dT]
    type = KokkosADDerivativeSlotMaterial
    ad_property = k
    slot = 1
    property_name = dk_dT
  []
[]

[Postprocessors]
  [dk_dS]
    type = KokkosElementIntegralMaterialProperty
    mat_prop = dk_dS
    execute_on = INITIAL
  []
  [dk_dT]
    type = KokkosElementIntegralMaterialProperty
    mat_prop = dk_dT
    execute_on = INITIAL
  []
[]

[Problem]
  solve = false
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
  execute_on = INITIAL
[]
