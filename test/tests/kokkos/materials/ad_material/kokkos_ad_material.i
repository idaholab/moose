# Integrals of a Kokkos AD material property k = k0 + a T^2 + g . x and of its stored derivative
# with respect to T, compared against the same quantities computed by a ParsedMaterial. The slots of
# the material are T and the unused S.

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
[]

[Kernels]
  [T]
    type = KokkosDiffusion
    variable = T
  []
[]

[Materials]
  [reference_ad]
    type = KokkosADQuadraticMaterial
    T = T
    k0 = 2
    a = 0.5
    g = '0.3 -0.7 0'
    property_name = k_reference
  []
  [reference_dk_dT]
    type = KokkosADDerivativeSlotMaterial
    ad_property = k_reference
    slot = 0
    property_name = dk_dT_reference
  []
  [dk_dT_parsed]
    type = ParsedMaterial
    property_name = dk_dT_parsed
    coupled_variables = T
    expression = 'T'
  []
  [reference_parsed]
    type = ParsedMaterial
    property_name = k_reference_parsed
    coupled_variables = T
    expression = '2 + 0.5 * T * T + 0.3 * x - 0.7 * y'
    extra_symbols = 'x y'
  []
[]

[Postprocessors]
  [reference]
    type = KokkosElementIntegralMaterialProperty
    mat_prop = k_reference
    execute_on = INITIAL
  []
  [reference_parsed]
    type = ElementIntegralMaterialProperty
    mat_prop = k_reference_parsed
    execute_on = INITIAL
  []
  [reference_dk_dT]
    type = KokkosElementIntegralMaterialProperty
    mat_prop = dk_dT_reference
    execute_on = INITIAL
  []
  [reference_dk_dT_parsed]
    type = ElementIntegralMaterialProperty
    mat_prop = dk_dT_parsed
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
