L   = 40
N   = 50
dt  = 1
h   = ${fparse L/N}
# eigenvalue of the discrete periodic Laplacian for the (1,1) sine mode
lam = ${fparse 4/h^2*(1-cos(2*pi*h/L))}

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = ${N}
  ny = ${N}
  xmax = ${L}
  ymax = ${L}
  elem_type = QUAD4
[]

[Problem]
  linear_sys_names = 'u'
[]

[Variables]
  [u]
    type = MooseLinearVariableFVReal
    solver_sys = 'u'
    initial_condition = 0
  []
[]

[LinearFVKernels]
  [diff]
    type = LinearFVDiffusion
    variable = u
    diffusion_coeff = 1
  []
  [forcing]
    type = LinearFVSource
    variable = u
    source_density = src
  []
  [dot]
    type = LinearFVTimeDerivative
    variable = u
  []
[]

[BCs]
  [Periodic]
    [manual_x]
      variable = u
      primary = 'left'
      secondary = 'right'
      translation = '${L} 0 0'
    []
    [manual_y]
      variable = u
      primary = 'bottom'
      secondary = 'top'
      translation = '0 ${L} 0'
    []
  []
[]

[Functions]
  [src]
    type = ParsedFunction
    expression = 'sin(2*pi*x/${L})*sin(2*pi*y/${L})'
  []
  # exact solution of the discrete scheme (implicit Euler) at t = n*dt
  [exact]
    type = ParsedFunction
    expression = 'sin(2*pi*x/${L})*sin(2*pi*y/${L})*(1-(1+${lam}*${dt})^(-t/${dt}))/${lam}'
  []
[]

[Executioner]
  type = Transient
  dt = ${dt}
  num_steps = 10
  petsc_options_iname = '-pc_type'
  petsc_options_value = 'lu'
[]

[Postprocessors]
  [u_left]  type = PointValue  variable = u  point = '0.4  10 0' []
  [u_right] type = PointValue  variable = u  point = '39.6 10 0' []
  [u_peak]  type = PointValue  variable = u  point = '10   10 0' []
  [l2_error]
    type = ElementL2FunctorError
    approximate = u
    exact = exact
  []
[]

[VectorPostprocessors]
  # crosses the left/right periodic pair
  [line_x]
    type = LineValueSampler
    variable = u
    start_point = '0.4 10 0'
    end_point   = '39.6 10 0'
    num_points = ${N}
    sort_by = x
    execute_on = 'FINAL'
  []
  # crosses the bottom/top periodic pair
  [line_y]
    type = LineValueSampler
    variable = u
    start_point = '10 0.4 0'
    end_point   = '10 39.6 0'
    num_points = ${N}
    sort_by = y
    execute_on = 'FINAL'
  []
[]

[Outputs]
  exodus = true
  [csv]
    type = CSV
    execute_on = 'FINAL'
  []
[]
