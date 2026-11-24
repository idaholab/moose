# LinearFVEnergyAdvection

This kernel adds the contributions of the energy advection term to the matrix
and right hand side of the energy equation system for the finite volume [SIMPLE.md]
segregated solver.

This kernel currently supports the advection of specific enthalpy $h$ or
temperature $T$. Parameter [!param](/LinearFVKernels/LinearFVEnergyAdvection/advected_quantity)
lets the user select `enthalpy` or `temperature`; the default is `enthalpy`.
For temperature advection, $h$ is defined as $h=c_p T$ and the specific heat
[!param](/LinearFVKernels/LinearFVEnergyAdvection/cp) may be either a constant
or a functor, for example the specific heat of a mixture. That definition is
exact only for a specific heat that does not depend on the temperature: a
mixture of phases of constant specific heat in any proportion is covered, but a
temperature dependent specific heat should use the enthalpy formulation. A
functor specific heat is evaluated on each face using the previous iterate,
which keeps the resulting system linear in the advected variable.

This term is described by $\nabla \cdot \left(\rho\vec{u} h \right)$ for enthalpy or $\nabla \cdot \left(\rho\vec{u} c_p T \right)$ for temperature. This term is present in the energy equation conservation for an incompressible/weakly-compressible formulation.

For FV, the integral of the advection term over a cell can be expressed as:

\begin{equation}
\int\limits_{V_C} \nabla \cdot \left(\rho\vec{u} h \right) dV \approx \sum\limits_f (\rho \vec{u}\cdot \vec{n})_{RC} h_f |S_f| \,
\end{equation}

where $h_f$ is a face enthalpy. The enthalpy acts as the advected quantity and an interpolation scheme (e.g. upwind) can be used to compute the face value. This kernel adds the face contribution for each face $f$ to the right hand side and matrix.

The face mass flux $(\rho \vec{u}\cdot \vec{n})_{RC}$ is provided by the [RhieChowMassFlux.md] object which uses pressure
gradients and the discrete momentum equation to compute face velocities and mass fluxes.
For more information on the expression that is used, see [SIMPLE.md].

The same kernel supports porous-medium energy transport when its mass flux is
provided by [PorousRhieChowMassFlux.md].

!syntax parameters /LinearFVKernels/LinearFVEnergyAdvection

!syntax inputs /LinearFVKernels/LinearFVEnergyAdvection

!syntax children /LinearFVKernels/LinearFVEnergyAdvection
