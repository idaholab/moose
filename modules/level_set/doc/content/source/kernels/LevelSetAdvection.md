# LevelSetAdvection

The level set equation is typically written as below. The `LevelSetAdvection` kernel implements its
advection portion.

\begin{equation}
\frac{\partial u}{\partial t} + \underbrace{\vec{v} \cdot \nabla u}_{\textrm{LevelSetAdvection}} = 0,
\end{equation}
where $u$ is the level set variable, $t$ is time, and $\vec{v}$ is a known velocity field that
advects the level set variable.

The weak form of this portion is: find $u_h$ such that

\begin{equation}
(\psi_i, \vec{v}\cdot\nabla u_h) = 0.
\end{equation}

## Conservative Form

With `conservative_form = true`, the kernel adds $u_h \nabla\cdot\vec{v}$ and solves the conservative
form of [!cite](olsson2005conservative):

\begin{equation}
(\psi_i, \nabla\cdot(\vec{v} u_h)) = 0.
\end{equation}

Summed over the test functions, the conservative residual is the flux of $\vec{v} u_h$ through the
boundary, so the integral of $u_h$ changes only by that flux. The two forms are the same equation
when $\vec{v}$ is divergence-free, but the discretized velocity, such as a nodal interpolant,
generally is not. Use the conservative form only when the exact velocity is divergence-free; for any
other velocity the advective form is the level set equation.

!listing modules/level_set/test/tests/kernels/advection/advection_conservative.i block=Kernels

## Example Syntax

This kernel is used in the [`Kernels`](syntax/Kernels/index.md) block together with a time derivative
kernel ([TimeDerivative](/TimeDerivative.md)).

!listing modules/level_set/test/tests/reinitialization/parent.i block=Kernels

!syntax parameters /Kernels/LevelSetAdvection

!syntax inputs /Kernels/LevelSetAdvection

!syntax children /Kernels/LevelSetAdvection

!bibtex bibliography
