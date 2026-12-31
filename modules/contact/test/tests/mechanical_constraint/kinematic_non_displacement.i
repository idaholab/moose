[GlobalParams]
  displacements = 'disp_x disp_y'
[]

[Mesh]
  [bottom]
    type = GeneratedMeshGenerator
    dim = 2
    ymin = -0.5
    ymax = 0
    boundary_name_prefix = bottom
  []
  [top]
    type = GeneratedMeshGenerator
    dim = 2
    xmax = 0.5
    ymax = 0.5
    boundary_name_prefix = top
    boundary_id_offset = 10
    subdomain_ids = 1
  []
  # Join the blocks at the node (0, 0) only, so that the element of the secondary node (0.5, 0)
  # holds a node of the primary face under it
  [stitch]
    type = StitchMeshGenerator
    inputs = 'bottom top'
    stitch_boundaries_pairs = 'bottom_top top_bottom'
    clear_stitched_boundary_ids = false
  []
  # Tilt the contact normal away from the coordinate axes
  [rotate]
    type = TransformGenerator
    input = stitch
    transform = ROTATE
    vector_value = '30 0 0'
  []
[]

[Variables]
  [T]
    # 0.01 above the stress-free temperature, so that the thermal stress presses the secondary
    # node on the primary face (see thermal_expansion_coeff)
    initial_condition = 300.01
  []
  [strain_zz]
    family = SCALAR
  []
[]

[Physics/SolidMechanics/QuasiStatic/all]
  strain = SMALL
  add_variables = true
  planar_formulation = GENERALIZED_PLANE_STRAIN
  scalar_out_of_plane_strain = strain_zz
  temperature = T
  eigenstrain_names = thermal
  use_automatic_differentiation = true
[]

[Kernels]
  [heat]
    type = ADDiffusion
    variable = T
  []
[]

[Contact]
  [contact]
    primary = bottom_top
    # The right side, so that the joined node is not a secondary node
    secondary = top_right
    model = frictionless
    formulation = kinematic
  []
[]

[BCs]
  [bottom_x]
    type = DirichletBC
    variable = disp_x
    boundary = bottom_bottom
    value = 0
  []
  [bottom_y]
    type = DirichletBC
    variable = disp_y
    boundary = bottom_bottom
    value = 0
  []
  [top_x]
    type = DirichletBC
    variable = disp_x
    boundary = top_top
    value = 0
  []
  [top_y]
    type = DirichletBC
    variable = disp_y
    boundary = top_top
    value = 0
  []
  [top_T]
    type = DirichletBC
    variable = T
    boundary = top_top
    value = 300.01
  []
  [bottom_T]
    type = DirichletBC
    variable = T
    boundary = bottom_bottom
    value = 300
  []
[]

[Materials]
  [elasticity]
    type = ADComputeIsotropicElasticityTensor
    youngs_modulus = 1e6
    poissons_ratio = 0.3
  []
  [thermal]
    type = ADComputeThermalExpansionEigenstrain
    temperature = T
    # With the 0.01 temperature rise: a thermal strain of 1e-4 and a stress of about 1e2, far above
    # the force change of the finite-difference step (about 0.4), so the node stays in contact. The
    # temperature columns of the displacement rows are then about 1e-4 of |J|, so that leaving them
    # out exceeds ratio_tol.
    thermal_expansion_coeff = 1e-2
    stress_free_temperature = 300
    eigenstrain_name = thermal
  []
  [stress]
    type = ADComputeLinearElasticStress
  []
[]

[Executioner]
  type = Transient
  solve_type = NEWTON
  num_steps = 1
[]
