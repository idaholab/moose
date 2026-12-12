# The Lagrange multiplier problem of lagrange_multiplier_dirichlet.i, solved by one weak form while
# a second weak form solves an unrelated problem for v, (v, w) = (1, w). The second weak form sets
# empty lists of boundary conditions and global scalar kernels, so it adds neither the essential
# boundary condition on u nor the equation of lambda to its system.

!include lagrange_multiplier_dirichlet.i

[Variables]
  [v]
    type = MFEMVariable
    fespace = H1FESpace
  []
[]

[Kernels]
  [v_mass]
    type = MFEMMassKernel
    variable = v
  []
  [v_source]
    type = MFEMDomainLFKernel
    variable = v
  []
[]

[WeakForms]
  [lagrange_multiplier]
    type = MFEMWeakForm
    kernels = 'diffusion source multiplier constraint'
    bcs = 'boundary'
  []
  [unrelated]
    type = MFEMWeakForm
    kernels = 'v_mass v_source'
    bcs = ''
    global_scalar_kernels = ''
  []
[]

[ProblemComposers]
  [lagrange_multiplier]
    type = MFEMWeakFormProblemComposer
    weak_form = lagrange_multiplier
  []
  [unrelated]
    type = MFEMWeakFormProblemComposer
    weak_form = unrelated
  []
[]

[Solvers]
  [direct]
    weak_form = lagrange_multiplier
  []
[]
