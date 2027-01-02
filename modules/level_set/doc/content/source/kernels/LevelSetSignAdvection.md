# LevelSetSignAdvection

This kernel implements the advection term of the monolithic conservative level set method of
[!cite](quezada2019monolithic). With the [time term](/LevelSetSignTimeDerivative.md) it advects the
smoothed sign $S_\epsilon(u_h)$ of a signed distance $u_h$ with the velocity $\vec{v}$. The kernel is
the term

\begin{equation}
  -\left(S_\epsilon(u_h)\,\vec{v}, \nabla\psi_i\right),
\end{equation}
the weak form of $\nabla\cdot(S_\epsilon(u_h)\,\vec{v})$ with the boundary flux dropped, which suits a
periodic or no-flux boundary. For a divergence-free $\vec{v}$ it equals
$\vec{v}\cdot\nabla S_\epsilon(u_h)$.

Summed over all $i$, with $\sum_i\psi_i = 1$ and $\nabla\sum_i\psi_i = 0$, the advection term is zero.
The time term then keeps $\int_\Omega S_\epsilon(u_h)\,d\Omega$ constant to the solver tolerance on
any mesh, which is the conservation of the method.

Where the flow crosses the boundary, the dropped flux is needed: add
[LevelSetSignAdvectionBC](/LevelSetSignAdvectionBC.md) on those boundaries.

The velocity may be a vector variable or a vector functor. Away from the front $S_\epsilon = \pm 1$ is
constant, so this term leaves a source $-S_\epsilon\left(\nabla\cdot\vec{v}_h, \psi_i\right)$ wherever the
discrete divergence of the velocity is not zero, and the [distance penalty](/LevelSetDistancePenalty.md)
must balance it. A velocity interpolated onto the mesh is far from divergence-free where elements of
different sizes meet, and the distance drifts there. On an adapted mesh, use instead a functor that
evaluates the velocity function at the quadrature points, such as an ADGenericVectorFunctorMaterial of
its components, which has no such source.

## Example Syntax

!listing modules/level_set/test/tests/kernels/monolithic/monolithic.i block=Kernels

!syntax parameters /Kernels/LevelSetSignAdvection

!syntax inputs /Kernels/LevelSetSignAdvection

!syntax children /Kernels/LevelSetSignAdvection

!bibtex bibliography
