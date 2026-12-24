# LevelSetNodalNormal

This object computes the unit interface normal $\hat{n}$ at the nodes from a lumped $L_2$
projection of the gradient of a level set $u_h$ and stores it in a `LAGRANGE_VEC` auxiliary
variable. At node $i$, with shape function $\psi_i$,

\begin{equation}
  \hat{n}_i = \frac{\boldsymbol{b}_i}{|\boldsymbol{b}_i|}, \qquad
  \boldsymbol{b}_i = \int_{\Omega} \psi_i \nablau_h \, d\Omega.
\end{equation}
The lumped projection of $\nablau_h$ is $\boldsymbol{b}_i / m_i$, where
$m_i = \int_{\Omega} \psi_i \, d\Omega$ is the lumped mass. Since $m_i > 0$, it does not change the
direction and is not computed.

The gradient of a linear Lagrange level set jumps across element faces, so a normal computed from it
at each quadrature point jumps from element to element. The projection gives a continuous normal. A
consistent (unlumped) projection oscillates where the gradient changes sharply
[!citep](lindbo2006finite) and distorts the interface [!citep](quezada2019monolithic), so the mass
matrix is lumped, as in [!cite](quezada2019monolithic).

## Gradient Magnitude Normalization

With `normalization = gradient_magnitude`, the normal is the ratio of two projections,

\begin{equation}
  \vec{q}_i = \frac{\int_{\Omega} \psi_i \nablau_h \, d\Omega}{\int_{\Omega} \psi_i |\nablau_h| \, d\Omega}.
\end{equation}
Its length is at most 1, because $|\int\psi_i\nablau_h| \le \int\psi_i|\nablau_h|$. It is 0 at
extrema of $u_h$, where the gradient changes sign and a unit vector is not defined. It is the
$\vec{q}$ of the monolithic conservative level set method of [!cite](quezada2019monolithic), used by
[/LevelSetDistancePenalty.md].

The normal can feed the `normal` parameter of [/LevelSetOlssonReinitialization.md]. It is computed at
`TIMESTEP_BEGIN` by default, so it is ready for the solve that follows.

## Example Syntax

!listing modules/level_set/test/tests/userobjects/nodal_normal/nodal_normal.i block=AuxVariables UserObjects

The [monolithic method](/LevelSetDistancePenalty.md) uses the gradient magnitude normalization:

!listing modules/level_set/test/tests/kernels/monolithic/monolithic.i block=UserObjects

!syntax parameters /UserObjects/LevelSetNodalNormal

!syntax inputs /UserObjects/LevelSetNodalNormal

!syntax children /UserObjects/LevelSetNodalNormal

!bibtex bibliography
