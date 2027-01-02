# LevelSetSignTimeDerivative

This kernel implements the time term of the monolithic conservative level set method of
[!cite](quezada2019monolithic). The unknown $u_h$ is a signed distance, positive inside the interface.
The equation advects its smoothed sign $S_\epsilon(u_h)$, which goes from $-1$ to $1$ across
$|u_h| < \epsilon$. The kernel is the term

\begin{equation}
  \left(\frac{S_\epsilon(u_h) - S_\epsilon(u_h^{old})}{\Delta t}, \psi_i\right).
\end{equation}
The kernel approximates $\partial S_\epsilon(u_h) / \partial t$ by this difference rather than by
$S_\epsilon'(u_h)\,\dot{u}_h$, so with the [advection](/LevelSetSignAdvection.md) term it conserves
the integral of $S_\epsilon(u_h)$ exactly: summing over $i$ with $\sum_i\psi_i = 1$ leaves
$\partial_t \int_\Omega S_\epsilon(u_h)\,d\Omega$ equal to the advective flux through the boundary.

In the residual, the difference is multiplied by $\partial\dot{u}/\partial u$ (`duDotDu`), which is
$1/\Delta t$ for implicit Euler and $2/\Delta t$ for Crank-Nicolson, whose other residuals are summed
at the new and old times rather than averaged. This is exact only for one-step schemes, so the kernel
allows only `implicit-euler` and `crank-nicolson` and errors under any other scheme.

## Example Syntax

!listing modules/level_set/test/tests/kernels/monolithic/monolithic.i block=Kernels

!syntax parameters /Kernels/LevelSetSignTimeDerivative

!syntax inputs /Kernels/LevelSetSignTimeDerivative

!syntax children /Kernels/LevelSetSignTimeDerivative

!bibtex bibliography
