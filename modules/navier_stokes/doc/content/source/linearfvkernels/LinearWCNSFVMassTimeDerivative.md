# LinearWCNSFVMassTimeDerivative

!syntax description /LinearFVKernels/LinearWCNSFVMassTimeDerivative

## Overview

This elemental kernel adds the mass storage term of the weakly-compressible continuity equation,

\begin{equation}
\epsilon \frac{\partial \rho}{\partial t} + \nabla \cdot (\rho \mathbf{u}) = 0,
\end{equation}

to the pressure equation of the segregated [SIMPLE.md] and [PIMPLE.md] solvers, with $\epsilon$
the porosity. Without it the pressure equation enforces $\nabla \cdot (\rho \mathbf{u}) = 0$.
The conservative storage term of a transported quantity $\phi$, such as the velocity or the
specific enthalpy $h$, expands as
$\partial (\rho \phi) / \partial t = \rho \, \partial \phi / \partial t + \phi \, \partial \rho / \partial t$.
The continuity equation should cancel the second term against $\phi \nabla \cdot (\rho \mathbf{u})$
from the advection term, but with $\nabla \cdot (\rho \mathbf{u}) = 0$ it remains. The energy
storage term is then $\partial (\rho h) / \partial t$ instead of $\rho \, \partial h / \partial t$.
For an ideal gas at nearly constant pressure, such as helium, $\rho \propto 1 / T$, so
$\rho h = \rho c_p T$ is nearly constant while the temperature changes. The storage term, and with
it the fluid heat capacity, then nearly vanishes.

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

as in compressible pressure-based solvers. With the time derivative weight $w_0 / \Delta t$ of the
time integrator, this adds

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
