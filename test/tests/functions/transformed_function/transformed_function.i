# Arrhenius-type diffusivity D(T, E) of temperature T and an environmental condition E,
# tabulated as ln(D) on a grid of 1e4 / T (rows) and E (columns). The function is called with T
# in the x slot and E in the y slot. The tabulated data are
#   ln(D) = 1 - 0.2 Y + (0.5 + 0.1 Y) E,  Y = 1e4 / T,
# which bilinear interpolation reproduces exactly, so 'diffusivity' must match the closed form.

# Evaluation points (T, E)
T1 = 750
E1 = 1.5
T2 = 1200
E2 = 0.4

[Mesh]
  type = GeneratedMesh
  dim = 1
[]

[Problem]
  solve = false
[]

[Functions]
  [lnD]
    type = PiecewiseBilinear
    data_file = ln_diffusivity.csv
    xaxis = 1 # environmental condition
    yaxis = 0 # 1e4 / temperature
  []
  [diffusivity]
    type = TransformedFunction
    function = lnD
    x_transform = '1e4 / x'
    expression = 'exp(f) + A * y'
    constant_names = 'A'
    constant_expressions = '0.5'
  []
[]

[Postprocessors]
  [D_1]
    type = FunctionValuePostprocessor
    function = diffusivity
    point = '${T1} ${E1} 0'
    outputs = none
  []
  [D_2]
    type = FunctionValuePostprocessor
    function = diffusivity
    point = '${T2} ${E2} 0'
    outputs = none
  []
  [diff]
    type = ParsedPostprocessor
    pp_names = 'D_1 D_2'
    expression = 'exact_1 := exp(1 - 2e3 / ${T1} + (0.5 + 1e3 / ${T1}) * ${E1}) + 0.5 * ${E1};
                  exact_2 := exp(1 - 2e3 / ${T2} + (0.5 + 1e3 / ${T2}) * ${E2}) + 0.5 * ${E2};
                  max(abs((D_1 - exact_1) / exact_1), abs((D_2 - exact_2) / exact_2))'
    outputs = none
  []
  [max_diff]
    type = TimeExtremeValue
    postprocessor = diff
    value_type = abs_max
  []
[]

[Executioner]
  type = Steady
[]

[Outputs]
  csv = true
[]
