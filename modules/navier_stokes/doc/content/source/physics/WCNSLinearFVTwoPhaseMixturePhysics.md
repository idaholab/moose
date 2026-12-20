# Navier Stokes Two Phase Mixture using a Linear Finite Volume discretization / WCNSLinearFVTwoPhaseMixturePhysics

!syntax description /Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics

## Equation(s)

This [Physics](Physics/index.md) adds terms to the flow and energy equations to account for the presence of a
two-phase mixture. If specified with the [!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/add_phase_transport_equation)
parameter, it can also solve for the advection-diffusion equation of a moving phase fraction.

!alert note
If the other phase is solid, the [!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/add_phase_transport_equation)
parameter should be set to false.

The phase fraction equation is the mass balance of the dispersed phase,

!equation
\dfrac{\partial (\rho_d \alpha_d)}{\partial t} + \nabla \cdot (\rho_d \alpha_d \bm{u}_d)
  - \nabla \cdot (\rho_d k \nabla \alpha_d) + \rho_d \alpha_e (\alpha_d - \alpha_c) = \Gamma

where:

- $\alpha_d$ and $\alpha_c = 1 - \alpha_d$ are the dispersed and continuous phase fractions
- $\rho_d$ is the dispersed phase density
- $\bm{u}_d$ is the dispersed phase velocity
- $k$ is the phase diffusivity
- $\alpha_e$ is the phase exchange coefficient
- $\Gamma$ is the interfacial mass transfer rate, the mass of dispersed phase generated per unit
  volume and time

The kernels created are:

- [LinearFVTimeDerivative.md] for the time derivative for a transient solve
- [LinearWCNSFV2PScalarAdvection.md] for the scalar advection term, advected at the dispersed phase
  velocity $\bm{u}_d = \bm{u}_m + \bm{u}_{Md}$, where $\bm{u}_{Md} = (1 - c_d)
  \bm{u}_{slip,d}$ is the drift velocity and $c_d$ the dispersed phase mass fraction. The
  drift velocity is supplied by [WCNSFV2PSlipVelocityFunctorMaterial.md], which derives
  it from the slip velocity it computes
- [LinearFVDiffusion.md] for the scalar diffusion term

Additionally, if a phase exchange coefficient is specified with the
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/alpha_exchange)
parameter, the phase exchange term is added using a [LinearFVReaction.md] and a [LinearFVSource.md],
which together reproduce the term implemented by [NSFVMixturePhaseInterface.md] in the nonlinear
finite volume discretization.

The momentum equations, if defined using a [WCNSLinearFVFlowPhysics.md], are modified in the presence of a two-phase
mixture. Density and viscosity should be set to their mixture values, see [#materials] for more information.
If specified with the
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/add_drift_flux_momentum_terms)
parameter, the diffusion (drift) stress is added to the momentum equations with the
[LinearWCNSFV2PMomentumDriftFlux.md] kernels, with the coefficient $\beta_d \beta_c / \rho_m$.

When an energy equation is present, the same parameter also adds the enthalpy carried by the
relative motion of the phases, with the [LinearWCNSFV2PEnergyDriftFlux.md] kernel. That term is
the energy counterpart of the diffusion stress and is proportional to the difference of the two
specific heats, so it vanishes when they are equal.

The fluid energy equation, if defined using a [WCNSLinearFVFluidHeatTransferPhysics.md], is modified in
the presence of a two-phase mixture. If specified with the
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/add_phase_change_energy_term)
parameter, a phase change source term is added to the fluid phase energy equation with the
[LinearFVPhaseChangeSource.md] kernel, the linear finite volume counterpart of the
[NSFVPhaseChangeSource.md] kernel the nonlinear discretization uses. The coefficient is lagged to the previous fixed
point iteration rather than differentiated, so the mushy zone may require tighter fixed point solve
tolerances than the nonlinear implementation.

An interfacial mass transfer rate $\Gamma$ is either prescribed with
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_mass_transfer)
or closed on the interfacial area concentration given by
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_area),
with [WCNSFV2PInterfacialMassTransferFunctorMaterial.md]. It is a [LinearFVSource.md] of the phase
equation. When
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_latent_heat)
is also given and an energy equation is present, the sink $-\Gamma h_{lat}$ is added to the energy
equation, which must then be solved for the temperature.

The pressure equation of the segregated algorithm enforces $\nabla \cdot (\rho_m \bm{u}_m) = 0$,
which holds only while the mixture density does not change in time. Setting
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/add_mass_density_transient)
adds the storage term of mixture continuity to it,

!equation
\dfrac{\partial \rho_m}{\partial t} = (\rho_d - \rho_c) \dfrac{\partial \alpha_d}{\partial t}
  + \alpha_d \dfrac{\partial \rho_d}{\partial t} + (1 - \alpha_d) \dfrac{\partial \rho_c}{\partial t}

with the phase density time derivatives given by
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/phase_2_density_time_derivative)
and
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/phase_1_density_time_derivative).
The first term is present wherever the phase fraction changes in time, even with constant phase
densities, so the storage term belongs in any transient in which the phases separate, mix or change
phase. Without it the mixture velocity cannot respond to the change of density: in a closed column,
a light dispersed phase then rises with the flux $\alpha_d \bm{u}_{Md}$ rather than the
$\alpha_d (1 - \alpha_d) \bm{u}_{Md}$ of a mixture that sinks to replace it, overpredicting the
separation by a factor $1/(1 - \alpha_d)$.

!alert note
The storage term couples the phase fraction to the pressure equation through the density difference
of the phases, which is large for a gas and a liquid. The phase fraction must then be under-relaxed
within the outer iterations, with an
[!param](/Executioner/SIMPLE/active_scalar_equation_relaxation) of 0.7 or below. With 0.9, the outer
iterations of a closed column with a density ratio of 1000 stall and the phase fraction exceeds one.

!alert note
With the storage term, the mass of a domain bounded by walls can only change if mass crosses those
walls. A phase fraction fixed on a wall together with a phase diffusivity carries the dispersed phase
through that wall, and the pressure equation then has no consistent solution.

!alert note
The advection slip momentum term is currently not supported in the linear finite volume discretization.

!alert note
This Physics does not create the interfacial area transport equation. The equation can be assembled
in the input from [LinearFVTimeDerivative.md], [LinearWCNSFV2PScalarAdvection.md] and
[LinearWCNSFV2PInterfaceAreaSourceSink.md], and its variable passed to
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_area)
to close the interfacial mass transfer on it.

!alert note
Mesh skewness combined with buoyancy is currently not supported, as the reconstruction of the buoyancy
forces has not been implemented yet.

## Advection of the phase fraction id=phase_advection

The phase fraction is advected at the dispersed phase velocity
$\vec{u}_m + \vec{u}_{Md}$, so the face flux of the phase equation carries a drift contribution
in addition to the mixture flux supplied by the Rhie-Chow object. The two are interpolated
separately, each with its own upwind direction, because they may oppose one another and the donor
cell of their sum is the wrong donor for whichever of them runs against it.

Both take the scheme named by
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/phase_advection_interpolation).
See [LinearWCNSFV2PScalarAdvection.md] for the assembled form.

## Mixture fluid properties id=materials

The fluid properties of mixture fluids depend on the phase fraction of each phase.
The density, the dynamic viscosity and the thermal conductivity are volume-weighted averages of the
two phase values and are computed with a [NSFVMixtureFunctorMaterial.md].

The specific heat is not. For $\rho_m c_{p,m} T$ to be the mixture enthalpy density $\sum_k
\alpha_k \rho_k c_{p,k} T$, the mixture specific heat has to be the *mass*-weighted average

!equation
c_{p,m} = \frac{\alpha_d \rho_d c_{p,d} + (1 - \alpha_d) \rho_c c_{p,c}}{\rho_m}

which the same [NSFVMixtureFunctorMaterial.md] computes through its
[!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/mass_weighted_prop_names) parameter.

These materials are defined by default by the `WCNSLinearFVTwoPhaseMixturePhysics` unless the
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/use_external_mixture_properties)
is set to true.

The gas mixture models defined in the fluid properties module cannot currently be used by this physics
without additional development.

!syntax parameters /Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics

!syntax inputs /Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics

!syntax children /Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics
