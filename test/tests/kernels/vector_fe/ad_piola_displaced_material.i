# The AD value of a Nedelec variable is read on the displaced mesh by a material only, on elements
# and on boundary faces. The kernels and boundary conditions that use the material property act on
# the undisplaced mesh, so no object requests AD shape function gradients on the displaced mesh,
# and the Piola map of the variable is the only path from the displacements to the residual of c.

[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  type = GeneratedMesh
  dim = 2
  nx = 2
  ny = 2
  elem_type = QUAD9
[]

[Variables]
  [disp_x]
    order = SECOND
  []
  [disp_y]
    order = SECOND
  []
  [e]
    family = NEDELEC_ONE
    order = FIRST
  []
  [c]
  []
[]

[Kernels]
  [disp_x]
    type = Diffusion
    variable = disp_x
  []
  [disp_y]
    type = Diffusion
    variable = disp_y
  []
  [e_wave]
    type = ADVectorFEWave
    variable = e
    x_forcing_func = 1
    y_forcing_func = 2
  []
  [c_diffusion]
    type = ADDiffusion
    variable = c
  []
  [c_reaction]
    type = ADReaction
    variable = c
  []
  # element value of the Nedelec variable on the displaced mesh
  [c_flux]
    type = ADFluxDivergence
    variable = c
    flux = e_ad_value
  []
[]

[BCs]
  # face value of the Nedelec variable on the displaced mesh
  [c_advection]
    type = ADConservativeAdvectionBC
    variable = c
    velocity_mat_prop = e_ad_value
    boundary = 'left right top bottom'
  []
  # BCs cannot be preset due to the Jacobian test. The position dependent displacements keep the
  # vertices of every edge apart in both coordinates, see ad_piola_displaced.i.
  [disp_x_left]
    type = FunctionDirichletBC
    preset = false
    function = '0.05 * y'
    boundary = 'left'
    variable = disp_x
  []
  [disp_x_right]
    type = FunctionDirichletBC
    preset = false
    function = '0.1 + 0.03 * y * y'
    boundary = 'right'
    variable = disp_x
  []
  [disp_y_bottom]
    type = FunctionDirichletBC
    preset = false
    function = '0.04 * x'
    boundary = 'bottom'
    variable = disp_y
  []
  [disp_y_top]
    type = FunctionDirichletBC
    preset = false
    function = '0.1 + 0.02 * x * x'
    boundary = 'top'
    variable = disp_y
  []
[]

[Materials]
  [e_values]
    type = VectorCoupledValuesMaterial
    variable = e
    request_dotdot = false
    use_displaced_mesh = true
  []
[]

[ICs]
  [disp_x]
    type = RandomIC
    variable = disp_x
    min = 0.01
    max = 0.09
  []
  [disp_y]
    type = RandomIC
    variable = disp_y
    min = 0.01
    max = 0.09
  []
  [e]
    type = VectorConstantIC
    variable = e
    x_value = 0.3
    y_value = 0.7
  []
  [c]
    type = FunctionIC
    variable = c
    function = '1 + x + 2 * y'
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

# The material also couples the time derivative of the variable, which needs a transient executioner
[Executioner]
  type = Transient
  solve_type = NEWTON
  num_steps = 1
[]
