# WCNSFV2PInterfacialMassTransferFunctorMaterial

This material computes the interfacial mass transfer rate of the two-phase mixture model ($\Gamma$ in the dispersed phase mass balance) from the transported interfacial area concentration.

## Formulation

The rate follows the interfacial energy jump condition. Heat reaching the interface converts mass
from one phase to the other, so the rate is the interfacial heat flux divided by the latent heat,

\begin{equation}
  \Gamma = \frac{\chi_p\, h_i \left(T - T_{sat}\right)}{h_{fg}} ~,
\end{equation}

with $\chi_p$ the interfacial area concentration, $h_i$ the interfacial heat transfer coefficient per
unit area and $h_{fg}$ the latent heat. Positive generates the dispersed phase.

The mixture model carries one energy equation and therefore one temperature, so the phases are in
thermal equilibrium with each other and the driving potential is the departure of that shared
temperature from saturation, not a difference between phase temperatures. The interface is at
saturation, so the enthalpy the transfer must supply is $h_{fg}$.

## The heat transfer coefficient

The coefficient is the bubbly-flow interfacial Nusselt number of RELAP5/MOD3, the modified Lee-Ryley
correlation of [!cite](relap5manual),

\begin{equation}
  h_i = \frac{k_c}{d_b}\left(2 + 0.74\, Re_b^{1/2}\right) ~,
  \qquad d_b = \frac{\psi \alpha}{\chi_p} ~,
  \qquad Re_b = \frac{\rho_c d_b \left|\vec{u}_s\right|}{\mu_c} ~,
\end{equation}

where $k_c$, $\rho_c$ and $\mu_c$ are the thermal conductivity, density and dynamic viscosity of the
continuous phase, $d_b$ the particle diameter, $\psi$ the shape factor, $\alpha$ the dispersed phase
volume fraction, $Re_b$ the particle Reynolds number and $\vec{u}_s$ the slip velocity. This is the
correlation with the Prandtl number dependence dropped, as that reference drops it for bubbly flow. The particle
size inverts the interfacial area concentration through the same relation
[LinearWCNSFV2PInterfaceAreaSourceSink.md](LinearWCNSFV2PInterfaceAreaSourceSink.md) uses, so both
describe the same particle population, and
[!param](/FunctorMaterials/WCNSFV2PInterfacialMassTransferFunctorMaterial/shape_factor) has to match
the value that object is given.

RELAP5 forms its volumetric coefficient as the product of this correlation with an interfacial area
of $3.6\alpha/d_b$, with $d_b$ half the largest bubble that survives breakup, the size at which
the ratio of inertia to surface tension, the Weber number, reaches 10. The transported area takes the place of
that algebraic estimate, and that substitution is the only change made to the reference closure: the
heat transfer physics is the correlation, the geometry is solved for.

## Limitations

- The correlation was validated with the algebraic interfacial area of RELAP5, not with a
  transported one.
- Rapid flashing and boiling at strong superheat are not supported.

## Use through the mixture Physics

The rate is normally created by
[WCNSLinearFVTwoPhaseMixturePhysics.md](WCNSLinearFVTwoPhaseMixturePhysics.md) rather than by hand.
Supplying
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_area),
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/T_saturation)
and
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_latent_heat)
builds this material and hands its property to the phase equation and to the latent heat term of the
energy equation. That property is named `<name of the Physics block>_interfacial_mass_transfer_rate`,
which is the name to give the
[!param](/LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink/mass_transfer_rate) of the
interfacial area source and sink, so that the area equation reads the same rate.

Supplying
[!param](/Physics/NavierStokes/TwoPhaseMixtureSegregated/WCNSLinearFVTwoPhaseMixturePhysics/interfacial_mass_transfer)
instead prescribes the rate, which is useful for exercising the coupling against a rate with an
analytic answer. The two are mutually exclusive.

!syntax parameters /FunctorMaterials/WCNSFV2PInterfacialMassTransferFunctorMaterial

!syntax inputs /FunctorMaterials/WCNSFV2PInterfacialMassTransferFunctorMaterial

!syntax children /FunctorMaterials/WCNSFV2PInterfacialMassTransferFunctorMaterial
