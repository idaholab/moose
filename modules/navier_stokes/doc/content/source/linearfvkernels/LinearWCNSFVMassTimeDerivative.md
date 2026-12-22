# LinearWCNSFVMassTimeDerivative

!syntax description /LinearFVKernels/LinearWCNSFVMassTimeDerivative

## Overview

This elemental kernel adds the mass storage term of the weakly-compressible continuity equation,

\begin{equation}
\epsilon \frac{\partial \rho}{\partial t} + \nabla \cdot (\rho \mathbf{u}) = 0,
\end{equation}

to the pressure equation of the segregated [PIMPLE.md] solver in transients, with $\epsilon$ the
porosity. Without it the pressure equation enforces $\nabla \cdot (\rho \mathbf{u}) = 0$ even
while the density changes, and the energy equation loses most of the fluid heat capacity.

The energy equation is solved in the conservative form
$\partial (\rho h) / \partial t + \nabla \cdot (\rho \mathbf{u} h) = \dots$, with $h$ the
specific enthalpy. Expanding both derivatives gives

\begin{equation}
\rho \frac{\partial h}{\partial t} + \rho \mathbf{u} \cdot \nabla h
+ h \left(\frac{\partial \rho}{\partial t} + \nabla \cdot (\rho \mathbf{u})\right) = \dots
\end{equation}

The term in parentheses is the continuity equation, so it vanishes and the heat capacity term is
$\rho \, \partial h / \partial t$. If the continuity equation lacks $\partial \rho / \partial t$,
only $\nabla \cdot (\rho \mathbf{u})$ vanishes, and an extra $h \, \partial \rho / \partial t$
remains. The storage term is then the full $\partial (\rho h) / \partial t$. For an ideal gas at
nearly constant pressure, such as helium, $\rho \propto 1 / T$, so $\rho h = \rho c_p T$ is nearly
constant while the temperature changes, and the storage term nearly vanishes. The momentum
equation gains the same extra $\mathbf{u} \, \partial \rho / \partial t$ term.

The density time derivative is that of the stored density
[!param](/LinearFVKernels/LinearWCNSFVMassTimeDerivative/rho), which must come from the same
time integrator and density states as the momentum and energy storage terms. Mass and energy are
then conserved to the solver tolerance. [WCNSLinearFVFlowPhysics.md] creates the stored density as
an auxiliary variable and adds this kernel in weakly-compressible transients.

## Implicit pressure dependence

When the density depends on the solved pressure, it is linearized about the current pressure
iterate $p^k$,

\begin{equation}
\rho \approx \rho^k + \psi \left(p - p^k\right), \qquad \psi = \frac{\partial \rho}{\partial p},
\end{equation}

as in the extension of pressure-based segregated solvers to compressible flows
[!cite](issa1986solution,vandoormaal1987segregated,karki1989pressure,demirdzic1993collocated,moukalled2016finite).
Only the storage term is linearized here. The all-speed methods also linearize the density in the
convective flux, which matters near sonic speeds. With the time derivative weight
$w_0 / \Delta t$ of the time integrator, this adds

\begin{equation}
\frac{w_0 \epsilon \psi V}{\Delta t} p
\end{equation}

to the matrix and the same coefficient times $p^k$ to the right hand side. The two cancel at
convergence, so $\psi$, given by [!param](/LinearFVKernels/LinearWCNSFVMassTimeDerivative/drho_dp),
only affects the convergence of the outer iterations and may be approximate. It keeps the matrix
symmetric and makes the solve stable at time steps below the acoustic time $L / c$, where an
explicit, lagged pressure dependence diverges. In a closed domain it also sets the pressure
level, which then follows from the conservation of the total mass.

!syntax parameters /LinearFVKernels/LinearWCNSFVMassTimeDerivative

!syntax inputs /LinearFVKernels/LinearWCNSFVMassTimeDerivative

!syntax children /LinearFVKernels/LinearWCNSFVMassTimeDerivative
