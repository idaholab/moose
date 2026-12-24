# LevelSetForcingFunctionSUPG

This kernel adds the Streamline Upwind/Petrov-Galerkin (SUPG) stabilization
term [!citep](brooks1982streamline, donea2003finite) to a forcing or source term of a partial differential equation:

\begin{equation}
\label{eq:LevelSetForcingFunctionSUPG:weak}
\left(-\tau \vec{v} \psi_i,\, f\right) = 0,
\end{equation}
where $\vec{v}$ is the level set velocity, $f$ is the forcing term and $\tau$ is defined by

\begin{equation}
\label{eq:LevelSetForcingFunctionSUPG:tau}
\tau = \frac{h}{2\|\vec{v}\|},
\end{equation}
where $h$ is the element length.

## Example Syntax

The LevelSetForcingFunctionSUPG [Kernel](syntax/Kernels/index.md) is used with a forcing term. For
example, a [BodyForce](/BodyForce.md) is defined in the `[Kernels]` block as follows.

!listing modules/level_set/test/tests/verification/1d_level_set_supg_mms/1d_level_set_supg_mms.i block=phi_forcing

The SUPG term for the same forcing function is then added in the `[Kernels]` block as follows.

!listing modules/level_set/test/tests/verification/1d_level_set_supg_mms/1d_level_set_supg_mms.i block=phi_forcing_supg


!syntax parameters /Kernels/LevelSetForcingFunctionSUPG

!syntax inputs /Kernels/LevelSetForcingFunctionSUPG

!syntax children /Kernels/LevelSetForcingFunctionSUPG



!bibtex bibliography
