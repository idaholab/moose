# Jacobian of Kokkos AD diffusion and an AD boundary flux whose coefficient r is computed by a chain
# of Kokkos AD materials: k(T, S), q(k, u) = k^2 + c u + g . x, and r(q) = q^2. The derivatives of k
# with respect to T and S compose through q and r into the Jacobian of the consumers. The materials
# are listed after their consumers, so that their slots are resolved in dependency order rather than
# input order.

[Mesh]
  [gen]
    type = GeneratedMeshGenerator
    dim = 2
    nx = 4
    ny = 4
    xmin = 1
    xmax = 2
  []
[]

[Variables]
  [T]
    [InitialCondition]
      type = FunctionIC
      function = '1 + 0.5 * x * y'
    []
  []
  [S]
    [InitialCondition]
      type = FunctionIC
      function = '0.5 + 0.2 * (x - y)'
    []
  []
  [u]
    [InitialCondition]
      type = FunctionIC
      function = '0.3 * x * x + 0.2 * x * y'
    []
  []
[]

[Kernels]
  [T]
    type = KokkosADMatDiffusion
    variable = T
    diffusivity = r
  []
  [S]
    type = KokkosADMatDiffusion
    variable = S
    diffusivity = q
  []
  [u]
    type = KokkosADMatDiffusion
    variable = u
    diffusivity = r
  []
[]

[BCs]
  [T]
    type = KokkosADMatNeumannBC
    variable = T
    boundary = 'right top'
    property = r
  []
[]

[Materials]
  [r]
    type = KokkosADChainedMaterial
    p = q
    property_name = r
  []
  [q]
    type = KokkosADChainedMaterial
    p = k
    v = u
    c = 0.4
    g = '0.2 -0.1 0'
    property_name = q
  []
  [k]
    type = KokkosADQuadraticMaterial
    T = T
    S = S
    k0 = 1
    a = 0.3
    b = 0.5
    g = '0.3 -0.2 0'
    property_name = k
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
