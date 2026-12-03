# LevelSetOlssonReinitialization

This kernel implements the non-time portion of the conservative "re-initialization" algorithm
of [!cite](olsson2005conservative). It transforms $u_h$ into a smooth function in the range $[0, 1]$
rather than a signed distance, which is useful for problems such as phase identification. The weak
form of the original re-initialization equation is: find $U_h$ such that

\begin{equation}
  \left(\frac{\partial U_h}{\partial \tau}, \psi_i\right) + \underbrace{\left(\nabla\psi_i, -f\hat{n}_{\ast} + \epsilon\nabla U_h\right)}_{\textrm{LevelSetOlssonReinitialization}} = 0
\end{equation}
holds for every admissible $\psi_i$, where $\tau$ is the pseudo time during the re-initialization,
$\hat{n}_{\ast}$ is the normal vector computed from the level set variable $u_h$ at pseudo time
$\tau=0$, $\epsilon$ is the interface thickness, $f\equiv U_h(1-U_h)$, and $U_h(\tau=0) = u_h$.

To avoid tangential diffusion, [!cite](olsson2007conservative) restrict the diffusive flux to the
normal direction. The weak form of the modified re-initialization equation is: find $U_h$ such that

\begin{equation}
  \left(\frac{\partial U_h}{\partial \tau}, \psi_i\right) + \underbrace{\left(\nabla\psi_i, -f\hat{n}_{\ast} + \epsilon\nabla U_h\cdot\hat{n}_{\ast}\hat{n}_{\ast}\right)}_{\textrm{LevelSetOlssonReinitialization}} = 0
\end{equation}
holds for every admissible $\psi_i$, with the symbols as above.

When steady state for $U_h$ is detected (see [/LevelSetOlssonTerminator.md]), the entire process is
repeated at time $t+\Delta t$.

The original re-initialization formulation is the default. The modified formulation is set with
`use_modified_reinitilization_formulation = true`. Without tangential diffusion, its pseudo-time solve
may not reach a steady state, so it is run for a fixed number of pseudo steps instead of with
[/LevelSetOlssonTerminator.md]. The [vortex](level_set/example_vortex.md) and
[Zalesak's disk](level_set/example_zalesak.md) examples take one pseudo step of $\Delta\tau = \epsilon/2$ after each time step, with
$\epsilon = h/2$ and the continuous normal of [/LevelSetNodalNormal.md]. This restores the width of
the profile while moving the interface little.

By default, $\hat{n}_{\ast}$ is computed from $\nabla u_h$ at each quadrature point, so it jumps
across element faces. The `normal` parameter takes a vector variable in its place, such as the
continuous normal computed by [/LevelSetNodalNormal.md].

## Example Syntax

The LevelSetOlssonReinitialization kernel is typically used in a reinitialization sub-app (see the
MOOSE [MultiApp](/MultiApps/index.md) system), with the `[Kernels]` block as follows.

!listing modules/level_set/test/tests/reinitialization/reinit.i block=Kernels

!syntax parameters /Kernels/LevelSetOlssonReinitialization

!syntax inputs /Kernels/LevelSetOlssonReinitialization

!syntax children /Kernels/LevelSetOlssonReinitialization

!bibtex bibliography
