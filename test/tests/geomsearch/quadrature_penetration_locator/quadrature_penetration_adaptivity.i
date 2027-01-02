# Two blocks separated by a gap, with the penetration searched from the quadrature points of both
# sides. The mesh is uniformly refined after the first time step, which forces the quadrature nodes
# of both boundaries to be regenerated.
#
# Searching from both sides is what matters here: with two quadrature boundaries, regenerating all
# of them on every call instead of the one that was asked for registers each quadrature node on its
# boundary twice, which MooseMesh::addQuadratureNode rejects.

[GlobalParams]
  # The displaced-mesh variant of this test adds 'displacements' here from the command line, which
  # moves the geometric search to the displaced mesh.
[]

[Mesh]
  [left]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 5
    boundary_name_prefix = left
  []
  [right]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 2
    ny = 4
    xmin = 1.1
    xmax = 2.1
    boundary_name_prefix = right
    boundary_id_offset = 10
    subdomain_ids = 1
  []
  [both]
    type = CombinerGenerator
    inputs = 'left right'
  []
[]

[Variables]
  [u]
  []
[]

[AuxVariables]
  # Zero everywhere, only used to form a displaced mesh
  [disp_x]
  []
  [disp_y]
  []

  # Elemental, so that PenetrationAux searches from the quadrature points
  [penetration_secondary]
    order = CONSTANT
    family = MONOMIAL
  []
  [penetration_primary]
    order = CONSTANT
    family = MONOMIAL
  []
[]

[Kernels]
  [diff]
    type = Diffusion
    variable = u
  []
[]

[AuxKernels]
  # One quadrature boundary per side of the gap
  [penetration_secondary]
    type = PenetrationAux
    variable = penetration_secondary
    boundary = right_left
    paired_boundary = left_right
  []
  [penetration_primary]
    type = PenetrationAux
    variable = penetration_primary
    boundary = left_right
    paired_boundary = right_left
  []
[]

[BCs]
  [hot]
    type = DirichletBC
    variable = u
    boundary = left_left
    value = 1
  []
  [cold]
    type = DirichletBC
    variable = u
    boundary = right_right
    value = 0
  []
[]

[Adaptivity]
  marker = refine
  max_h_level = 1
  [Markers]
    [refine]
      type = UniformMarker
      mark = refine
    []
  []
[]

[Postprocessors]
  [penetration_secondary_avg]
    type = SideAverageValue
    variable = penetration_secondary
    boundary = right_left
  []
  [penetration_primary_avg]
    type = SideAverageValue
    variable = penetration_primary
    boundary = left_right
  []
  [num_dofs]
    type = NumDOFs
  []
[]

[Executioner]
  type = Transient
  num_steps = 3
  dt = 0.1
  nl_abs_tol = 1e-12
[]

[Outputs]
  csv = true
[]
