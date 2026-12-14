# Diffusion-reaction problem on a unit square that is periodic in both x and y, so that all four
# corner vertices are identified through the two lattice vectors. Neither the exact solution nor
# its normal derivative vanishes on the boundary, so Dirichlet or Neumann conditions in place of
# either periodic pair would give a different solution.

[Mesh]
  lattice_vectors = '1 0; 0 1'
  [square]
    type = MFEMGeneratedMeshGenerator
    dim = 2
    nx = 16
    ny = 16
  []
[]

[Problem]
  type = MFEMProblem
[]

[Functions]
  # The phase offset of 1 keeps the source nonzero at the corners
  [source]
    type = ParsedFunction
    expression = 'sin(2*pi*(x+y)+1)'
  []
  # The Laplacian of the source is -8 pi^2 times the source, so this solves -div(grad(u)) + u = source
  [exact]
    type = ParsedFunction
    expression = 'sin(2*pi*(x+y)+1)/(1+8*pi*pi)'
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

[Kernels]
  [diff]
    type = MFEMDiffusionKernel
    variable = u
  []
  [mass]
    type = MFEMMassKernel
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
  [l2_error]
    type = MFEML2Error
    variable = u
    function = exact
  []
[]

[Outputs]
  csv = true
[]
