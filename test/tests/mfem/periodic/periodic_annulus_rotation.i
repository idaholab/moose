# Diffusion problem on a quarter of the annulus 1 < r < 2, made periodic by the four-fold rotational
# symmetry about the z axis. The source has the same symmetry, and neither it nor its angular
# derivative vanishes on the periodic planes, so Dirichlet or Neumann conditions there would give a
# different solution.

[Mesh]
  # Written by AnnularMeshGenerator with nr = 8, nt = 16, rmin = 1, rmax = 2, dmin = 0, dmax = 90,
  # quad_subdomain_id = 1, tri_subdomain_id = 2 and boundary_id_offset = 1, as MFEM needs positive
  # attributes
  type = MFEMFileMesh
  file = ../mesh/quarter_annulus.e
  rotational_symmetry_axes = '0 0 1'
  rotational_symmetry_orders = '4'
[]

[Problem]
  type = MFEMProblem
[]

[Functions]
  # r^4 (cos(4 theta) + sin(4 theta))
  [source]
    type = ParsedFunction
    expression = 'x^4 - 6*x^2*y^2 + y^4 + 4*x*y*(x^2 - y^2)'
  []
[]

[FESpaces]
  [H1FESpace]
    type = MFEMScalarFESpace
    fec_type = H1
    fec_order = FIRST
  []
[]

[Variables]
  [u]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[BCs]
  [arcs]
    type = MFEMScalarDirichletBC
    variable = u
    boundary = 'rmin rmax'
    coefficient = 0.0
  []
[]

[Kernels]
  [diff]
    type = MFEMDiffusionKernel
    variable = u
  []
  [source]
    type = MFEMDomainLFKernel
    variable = u
    coefficient = source
  []
[]

[Solvers]
  [boomeramg]
    type = MFEMHypreBoomerAMG
  []
  [main]
    type = MFEMHyprePCG
    preconditioner = boomeramg
    l_tol = 1e-14
    l_max_its = 1000
  []
[]

[Executioner]
  type = MFEMSteady
  device = cpu
[]

[Postprocessors]
  [solution_l2_norm]
    type = MFEML2Error
    variable = u
    function = 0
  []
[]

[Outputs]
  csv = true
[]
