# WCNSFV2PMomentumDriftFlux

This object implements the diffusion, or drift, stress of the two-phase mixture model, assembled
on the left hand side of the mixture momentum equation,

\begin{equation}
+ \nabla \cdot \left( \frac{\beta_d \beta_c}{\rho_m}\, \bm{u}_{slip,d} \otimes \bm{u}_{slip,d}
\right) \,,
\end{equation}

where:

- $\beta_d = \alpha_d \rho_d$ and $\beta_c = (1 - \alpha_d) \rho_c$ are the partial densities of
  the dispersed and continuous phases,
- $\rho_m = \beta_d + \beta_c$ is the mixture density,
- $\bm{u}_{slip,d}$ is the slip velocity of the dispersed phase $d$ relative to the continuous phase.

The derivation and the coefficient are the same as for the linear finite volume counterpart,
[LinearWCNSFV2PMomentumDriftFlux.md].

The user can set the slip velocity from their specific calculations.
However, we recommend the usage of [ADWCNSFV2PSlipVelocityFunctorMaterial.md] for
computing the slip velocity.

!alert note
The coefficient $\beta_d \beta_c / \rho_m$ holds for a single dispersed phase only.

!alert note
Because the mixture density is computed inside `WCNSFV2PMomentumDriftFlux`, this kernel
is not compatible with mixture fluid properties in the fluid properties module that do
not use a linear volume mixing for densities.

!syntax parameters /FVKernels/WCNSFV2PMomentumDriftFlux

!syntax inputs /FVKernels/WCNSFV2PMomentumDriftFlux

!syntax children /FVKernels/WCNSFV2PMomentumDriftFlux
