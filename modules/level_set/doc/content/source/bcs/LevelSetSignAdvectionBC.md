# LevelSetSignAdvectionBC

This boundary condition implements the boundary flux of the monolithic conservative level set method of
[!cite](quezada2019monolithic). The [advection kernel](/LevelSetSignAdvection.md) is the weak form
$-\left(S_\epsilon(u_h)\,\vec{v}, \nabla\psi_i\right)$ of $\nabla\cdot(S_\epsilon(u_h)\,\vec{v})$ with the
boundary term dropped, so its natural condition is $S_\epsilon(u_h)\,\vec{v}\cdot\hat{n} = 0$. Where the
flow crosses the boundary, that condition is wrong: it gives the boundary nodes a spurious source and
creates a false interface at inflow. This boundary condition adds the boundary term

\begin{equation}
  \left(\psi_i, S_\epsilon(u_h)\,\vec{v}\cdot\hat{n}\right)_{\partial\Omega},
\end{equation}
which completes the weak form. Summing over all $i$ with $\sum_i\psi_i = 1$, the integral of
$S_\epsilon(u_h)$ then changes only by what crosses the boundary,

\begin{equation}
  \frac{d}{dt}\int_\Omega S_\epsilon(u_h)\,d\Omega = -\int_{\partial\Omega} S_\epsilon(u_h)\,\vec{v}\cdot\hat{n}\,dA.
\end{equation}

The flux uses the interior value $S_\epsilon(u_h)$ at inflow too, because the value outside the domain
is not known. This is exact while the interface stays clear of the boundary, where $S_\epsilon = \pm 1$.

The velocity may be a vector variable or a vector functor, and should be the same one the
[advection kernel](/LevelSetSignAdvection.md) uses.

## Example Syntax

The test rotates a circle about the center of the square, so the flow crosses every side.

!listing modules/level_set/test/tests/bcs/sign_advection/sign_advection.i block=BCs

!syntax parameters /BCs/LevelSetSignAdvectionBC

!syntax inputs /BCs/LevelSetSignAdvectionBC

!syntax children /BCs/LevelSetSignAdvectionBC

!bibtex bibliography
