# LevelSetTimeDerivativeSUPG

This kernel adds the Streamline Upwind/Petrov-Galerkin (SUPG) stabilization
term [!citep](brooks1982streamline, donea2003finite) to the time term of the level set equation:

\begin{equation}
\label{eq:LevelSetTimeDerivativeSUPG:weak}
\left(-\tau \vec{v} \psi_i,\, \frac{\partial u_h}{\partial t}\right) = 0,
\end{equation}
where $\vec{v}$ is the level set velocity and $\tau$ is defined by

\begin{equation}
\label{eq:LevelSetTimeDerivativeSUPG:tau}
\tau = \frac{h}{2\|\vec{v}\|},
\end{equation}
where $h$ is the element length.

## Example Syntax

The LevelSetTimeDerivativeSUPG [Kernel](syntax/Kernels/index.md) is used with a complete level set equation.
The following input provides the objects for the complete level set equation with SUPG stabilization.

!listing modules/level_set/examples/vortex/vortex_reinit.i block=Kernels

!syntax parameters /Kernels/LevelSetTimeDerivativeSUPG

!syntax inputs /Kernels/LevelSetTimeDerivativeSUPG

!syntax children /Kernels/LevelSetTimeDerivativeSUPG



!bibtex bibliography
