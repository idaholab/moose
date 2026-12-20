# PorousFlowVinsomeWesterveldHeatExchange

!syntax description /Kernels/PorousFlowVinsomeWesterveldHeatExchange

This Kernel adds conductive heat exchange between a fracture represented by lower-dimensional elements and the matrix on its faces, without meshing the matrix.  It uses the heat content of the matrix,

\begin{equation}
I(t) = \int_{0}^{\infty} \left(T(z, t) - T_{\mathrm{ref}}\right) \mathrm{d}z \ ,
\end{equation}

that [PorousFlowPorosityVinsomeWesterveld](PorousFlowPorosityVinsomeWesterveld.md) computes using the semi-analytic method of [!cite](vinsome1980).  That Material must therefore be used for the porosity of the fracture.  [!cite](vinsome1980) developed the method for exactly this purpose: computing heat exchange with cap and base rock in thermal reservoir simulators.

The energy balance of the matrix gives $\mathrm{d}I/\mathrm{d}t = -\kappa\, \partial T / \partial z |_{z=0}$, so the heat flowing from one face of the matrix into the fracture, per unit fracture area, is $\lambda_{m}\, \partial T / \partial z |_{z=0} = -(\rho c)_{m}\, \mathrm{d}I/\mathrm{d}t$, where $\lambda_{m} = \kappa (\rho c)_{m}$ is the matrix thermal conductivity.  This Kernel adds

\begin{equation}
N (\rho c)_{m} \frac{I - I^{\mathrm{old}}}{\Delta t}
\end{equation}

to the residual of the fracture's energy equation, where $N$ is [!param](/Kernels/PorousFlowVinsomeWesterveldHeatExchange/number_of_faces) (2 for a fracture inside the matrix) and $(\rho c)_{m}$ is [!param](/Kernels/PorousFlowVinsomeWesterveldHeatExchange/matrix_volumetric_heat_capacity).  When the matrix cools, $I$ decreases and the fracture gains heat.  The Kernel is lumped to the nodes, like [PorousFlowEnergyTimeDerivative](PorousFlowEnergyTimeDerivative.md).

Because the same $I$ is used for the thermal opening of the fracture and for the heat exchange, the heat gained by the fracture equals the heat lost by the matrix.  If [!param](/Materials/PorousFlowPorosityVinsomeWesterveld/matrix_thickness) is given, the matrix is a layer with an insulated far side, for instance the rock between parallel fractures, so it can supply only a finite amount of heat.  Set [!param](/Materials/PorousFlowPorosityVinsomeWesterveld/thermal_opening_coeff) to zero to model heat exchange without thermal opening.

[!param](/Kernels/PorousFlowVinsomeWesterveldHeatExchange/matrix_volumetric_heat_capacity) must be consistent with the [!param](/Materials/PorousFlowPorosityVinsomeWesterveld/matrix_thermal_diffusivity) of the Material: the matrix thermal conductivity is their product.

The residual has units of heat per unit time per unit fracture area, which is appropriate when the fracture is represented by lower-dimensional elements whose porosity is the fracture aperture.  The assumptions and limitations of [PorousFlowPorosityVinsomeWesterveld](PorousFlowPorosityVinsomeWesterveld.md) apply.  In particular, the Vinsome-Westerveld profile underestimates the magnitude of $I$, and hence of the heat exchanged, by $3.3\%$ for a step change in fracture temperature once the time step is small compared with the elapsed time.

## Verification

In the test below, a fracture with heat capacity $C = 1$ starts at $T = 50$ and the matrix at $T_{\mathrm{ref}} = 200$, with $(\rho c)_{m} = 7/26$ and $\kappa = 10^{-6}$.  Implicit Euler time stepping gives $C(T - T^{\mathrm{old}}) + 2(\rho c)_{m}(I - I^{\mathrm{old}}) = 0$.  After one time step of $4\times 10^{6}$ s, $I = 13\theta/7$ with $\theta = T - 200$, so $T = 125$ exactly.  Later time steps agree with an independent calculation, and $C(T - 50) = -2(\rho c)_{m} I$ holds at every step, so energy is conserved.  With a matrix layer of thickness $L = 1$, the temperature approaches the equilibrium $T = 102.5$, at which the fracture and the layer have exchanged all the heat the layer can hold.

!listing modules/porous_flow/test/tests/vinsome_westerveld_heat_exchange/heat_exchange_step.i block=Kernels

!syntax parameters /Kernels/PorousFlowVinsomeWesterveldHeatExchange

!syntax inputs /Kernels/PorousFlowVinsomeWesterveldHeatExchange

!syntax children /Kernels/PorousFlowVinsomeWesterveldHeatExchange
