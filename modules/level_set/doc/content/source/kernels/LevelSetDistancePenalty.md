# LevelSetDistancePenalty

This kernel implements the penalty that keeps the unknown of the monolithic conservative level set
method of [!cite](quezada2019monolithic) a signed distance. It is the term

\begin{equation}
  \left(\nabla\psi_i, \lambda(\nabla u_h - \vec{q})\right),
\end{equation}
where $\vec{q}$ is a continuous approximation of the normal $\nabla u_h / |\nabla u_h|$ computed by
[/LevelSetNodalNormal.md] with `normalization = gradient_magnitude`. Where $u_h$ is a signed distance,
$\nabla u_h = \vec{q}$ and the term vanishes. Elsewhere it diffuses $u_h$ along the normal toward
$|\nabla u_h| = 1$. The [advection](/LevelSetSignAdvection.md) and
[time](/LevelSetSignTimeDerivative.md) terms are written in $S_\epsilon(u_h)$, and $S'_\epsilon = 0$
outside the band $|u_h| < \epsilon$, so there the penalty alone moves $u_h$.

## Time Integration

The penalty is evaluated at the new time alone under both implicit Euler and Crank-Nicolson. The
kernel is added to the time residual, which Crank-Nicolson neither averages with the old step nor
halves, and its residual is multiplied by $\partial\dot{u}/\partial u \cdot \Delta t$: 1 for implicit
Euler and 2 for Crank-Nicolson, whose time residual is $2(u - u^{old}) / \Delta t + f^{new} + f^{old}$.
`lambda` is therefore entered as above, with no doubling and no tags.

This departs from the averaged penalty of the paper. Outside the band $S'_\epsilon = 0$, so the
equation has no time derivative there, and Crank-Nicolson's average of such an equation flips its
error from step to step without damping it. The treatment is first order in time, for the
$O(h)$ penalty term only. The kernel errors under any scheme other than `implicit-euler` and `crank-nicolson`.

## Penalty Coefficient

The coefficient $\lambda$ is a velocity. Following equation 28 of [!cite](quezada2019monolithic) it is
chosen as

\begin{equation}
  \lambda = \frac{h\,U}{\max\left|d_0 - \bar{d}_0\right|},
\end{equation}
where $h$ is the mesh size, $U$ a velocity scale, $d_0$ the initial signed distance and $\bar{d}_0$
its mean. The test input evaluates it with $U = 1$.

## Normal at the Middle of the Step

The method of [!cite](quezada2019monolithic) takes $\vec{q}$ from the level set at the middle of the
step. In MOOSE this needs only fixed-point iterations of the executioner, because
[/LevelSetNodalNormal.md] is a `TIMESTEP_BEGIN` user object that MOOSE reruns at the start of each
iteration. With a fixed number of iterations and no convergence check, the first solve uses $\vec{q}$
from the start of the step, and each later solve uses $\vec{q}$ recomputed from the previous result.
The test uses two iterations. The examples use four, because with two the
[vortex example](level_set/example_vortex.md) leaves a thin strip of its tail behind, just below the
threshold, where the bubble should have returned. Each iteration costs one solve.

!listing modules/level_set/test/tests/kernels/monolithic/monolithic.i block=Executioner

## Example Syntax

!listing modules/level_set/test/tests/kernels/monolithic/monolithic.i block=Kernels

!syntax parameters /Kernels/LevelSetDistancePenalty

!syntax inputs /Kernels/LevelSetDistancePenalty

!syntax children /Kernels/LevelSetDistancePenalty

!bibtex bibliography
