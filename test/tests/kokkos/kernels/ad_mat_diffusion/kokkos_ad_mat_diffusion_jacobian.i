# Jacobian of Kokkos AD diffusion with a diffusivity k = k0 + a T^2 + g . x from a Kokkos AD
# material. The material carries derivatives with respect to T, which reach the Jacobian of a kernel
# of T and of a kernel of u, which k does not depend on. A second material, restricted to one block,
# depends on a second variable c on that block. Boundary fluxes read the face values of the
# properties.

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    xmin = 1
    xmax = 2
  []
  [block]
    type = SubdomainBoundingBoxGenerator
    input = gen
    block_id = 1
    bottom_left = '1.5 0 0'
    top_right = '2 1 0'
  []
[]

[Variables]
  [T]
    [InitialCondition]
      type = FunctionIC
      function = '1 + x * y'
    []
  []
  [u]
    [InitialCondition]
      type = FunctionIC
      function = 'x * x + 3 * x * y'
    []
  []
  [c]
    [InitialCondition]
      type = FunctionIC
      function = '2 + x - y'
    []
  []
[]

[Kernels]
  [T]
    type = KokkosADMatDiffusion
    variable = T
    diffusivity = k
  []
  [u]
    type = KokkosADMatDiffusion
    variable = u
    diffusivity = k
  []
  [c]
    type = KokkosADMatDiffusion
    variable = c
    diffusivity = kc
  []
[]

[BCs]
  [T]
    type = KokkosADMatNeumannBC
    variable = T
    boundary = 'right top'
    property = k
  []
  [u]
    type = KokkosADMatNeumannBC
    variable = u
    boundary = 'right top'
    property = k
  []
  [c]
    type = KokkosADMatNeumannBC
    variable = c
    boundary = 'right top'
    property = kc
  []
[]

[Materials]
  [k]
    type = KokkosADQuadraticMaterial
    T = T
    k0 = 2
    a = 0.5
    g = '0.3 -0.7 0'
    property_name = k
  []
  [kc_0]
    type = KokkosADQuadraticMaterial
    block = 0
    T = T
    k0 = 1
    a = 0.2
    property_name = kc
  []
  [kc_1]
    type = KokkosADQuadraticMaterial
    block = 1
    T = c
    k0 = 3
    a = 0.4
    g = '0.5 0.2 0'
    property_name = kc
  []
[]

[Preconditioning]
  [smp]
    type = SMP
    full = true
  []
[]

[Executioner]
  type = Steady
  solve_type = NEWTON
[]
