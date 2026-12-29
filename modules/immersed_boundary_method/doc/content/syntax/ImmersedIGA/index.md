# ImmersedIGA System

The `[ImmersedIGA]` block solves continuous finite element problems on a fixed Cartesian background
mesh that does not follow the geometry. A closed faceted surface splits the background into a
physical domain $\Omega$ and a fictitious domain. The surface is a set of `EDGE2` loops in 2D or a
`TRI3` triangulation, such as an STL file, in 3D. Cut cells keep their full basis, as in the finite
cell method [!citep](parvizian2007finite, duster2008finite, schillinger2015finite), and boundary
conditions are imposed weakly on the surface [!citep](burman2015cutfem). On the background of
[BSplineBoxMeshGenerator](BSplineBoxMeshGenerator.md) the trial space is the B-spline space of
isogeometric analysis [!citep](hughes2005isogeometric, borden2011isogeometric), which gives the
immersogeometric method of [!cite](kamensky2015immersogeometric).

The block changes only quadrature weights. The surface quadrature, the boundary conditions and the
face stabilization described below complete the method.

## Method

### Volume weights

Let $B$ be the background mesh and $\alpha$ the indicator, equal to 1 in $\Omega$ and to
$\epsilon$ = [!param](/ImmersedIGA/ImmersedIGAAction/outside_factor) elsewhere. Every volume
integral is taken over $B$ with weight $\alpha$. For $-\nabla\cdot(k\nabla u) + r u = f$,

!equation id=immersed-bulk-residual
R_B(u, v) = \int_B \alpha \left(k\nabla u\cdot\nabla v + r u v - f v\right) dV .

The small positive $\epsilon$ keeps the basis functions supported only in the fictitious domain from
making the matrix singular. The default is $10^{-10}$.

Kernels, materials and Jacobians are evaluated at the standard Gauss points. The weights are set
through the interface the XFEM module also uses. With
[!param](/ImmersedIGA/ImmersedIGAAction/volume_quadrature) `= moments`, the default, the weights of
a cut cell are fitted to the cut geometry. Let $K$ be a cut cell, $\xi_i$ the $n$ Gauss nodes per direction of its
reference cell, $w_i$
the full cell weights and $L_i$ the tensor Lagrange polynomials with $L_i(\xi_j) = \delta_{ij}$. The
fitted weight of node $i$ is

!equation id=immersed-moment-weights
W_i = \epsilon\, w_i + (1-\epsilon) \int_{\widehat{K\cap\Omega}} L_i(\xi)\, d\xi ,

where $\widehat{K\cap\Omega}$ is the physical part of $K$ mapped to the reference cell.

This is moment fitting [!citep](muller2013highly, sudhakar2013quadrature) without a linear solve, because the moment
matrix of the $L_i$ at their own nodes is the identity. The rule integrates every polynomial of
degree $n-1$ in each direction exactly over the faceted cut region, up to roundoff. In 2D the
integrals are computed on vertical slabs between the polygon edges. In 3D the cut polyhedron is never
built. Let $H_k(z)$ be the integral of $L_k$ from the bottom of the cell to $z$. Then
$\partial_z (L_i L_j H_k) = L_i L_j L_k$ in the cell, and the divergence theorem turns the volume
integral into an integral of $L_i L_j H_k\, n_z$ over the surface triangles above the cell bottom.

Some fitted weights are negative. With at least $2p+1$ Gauss nodes per direction on the cut cells of
a basis of degree $p$, the mass and stiffness integrands are integrated exactly and the cell
matrices stay positive semidefinite. This holds for constant coefficients.
Varying or nonlinear coefficients are not integrated exactly. `FIFTH` gives three nodes ($p=1$); `EIGHTH` or `NINTH` give
five ($p=2$).

!alert warning title=Materials and sources in the fictitious domain
Every Gauss point of a cut cell contributes to the result, including the points in the fictitious
domain, and their weights can be negative. Materials and sources must be defined and smooth across
the surface. A property that is undefined or discontinuous there gives wrong results without an
error. A nonnegative moment fit [!citep](garhuom2022nonnegative) would lift this requirement and is
not implemented.

With `volume_quadrature = indicator`, each Gauss point gets the weight 1 or $\epsilon$ from a point
classification. This works on any background, but it misses thin cuts and does not reach the
optimal convergence rates.

### Surface quadrature

[ImmersedSurfaceQuadrature](ImmersedSurfaceQuadrature.md) places Gauss points on the facets. Each
point belongs to the background cell that contains it and carries the unit normal $n$ pointing out
of $\Omega$. With `partition_on_grid = true`, the default, the facets are clipped at the cell faces.
Each piece then lies in one cell, where the integrand is a single polynomial, and the Gauss rule
integrates it exactly up to its order.

### Face weights

Face integrals, used by DG and interface kernels, get the pointwise indicator weights, 1 or
$\epsilon$, for both volume rules. The ghost penalty divides these weights out and integrates each
face in full. The neighbor volume of a face, which DG kernels use as a length scale, carries the
volume weights.

### Boundary conditions

[ImmersedNitscheBC](ImmersedNitscheBC.md) imposes $u = g$ on the surface $\Gamma$ with Nitsche's
method [!citep](nitsche1971variationsprinzip):

!equation id=immersed-nitsche-residual
R_\Gamma(u, v) = \int_\Gamma \left[-(1-\epsilon)\, k\,\partial_n u\, v
  - s\,(1-\epsilon)\, k\,\partial_n v\,(u-g) + \frac{\beta k}{h}(u-g)\, v\right] dS ,

with $s=1$ for the symmetric and $s=-1$ for the nonsymmetric form. The factor $1-\epsilon$ is the
jump of $\alpha$ across $\Gamma$. Integrating the weighted volume operator by parts leaves it on
every surface flux, so all flux terms of the module carry it; the penalty term does not.
[ImmersedFluxBC](ImmersedFluxBC.md) prescribes the flux $k\,\partial_n u$ and
[ImmersedAdvectiveFluxBC](ImmersedAdvectiveFluxBC.md) the upwind advective flux. Flow walls are
described on the [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) page.

### Ghost penalty

A cell with only a sliver in $\Omega$ contributes almost nothing to the matrix. This makes the
system ill conditioned and weakens the Nitsche penalty, whose stability rests on a trace inequality
over the whole cell [!citep](deprenter2018note). The ghost penalty of
[ImmersedDerivativeJump](ImmersedDerivativeJump.md) [!citep](burman2010ghost, burman2012fictitious)
penalizes the jumps of the normal derivatives across the faces of cut cells,

!equation id=immersed-ghost-penalty
\sum_F \int_F \gamma_1\, k\, h\, [\partial_n u][\partial_n v]
  + \gamma_2\, k\, h^3\, [\partial_{nn} u][\partial_{nn} v]\, dS ,

which ties the sliver to its neighbors. Here $h$ is the smaller edge length of the two cells that
share the face $F$; the Nitsche penalty uses the cell diagonal instead. The jumps of a smooth solution vanish, so the term does not
change the problem being solved. On a Cartesian background, a spline of degree $p$ is $C^{p-1}$
across interior faces and its normal derivatives of order above $p$ vanish, so only the derivative of
order $p$ can jump. Linear splines see only $\gamma_1$ and quadratic splines only $\gamma_2$. A
quadratic $C^0$ Lagrange basis sees both.

## Setting up a problem

The input below is the `flower` test. It solves a manufactured Poisson problem inside a nonconvex
polygon on a quadratic B-spline background:

- `[Mesh]`: the surface is a closed curve saved with `save_with_name`, and the background is a
  degree 2 patch. [FictitiousElementDeletionGenerator](FictitiousElementDeletionGenerator.md)
  deletes the cells entirely in the fictitious domain and moves the cut cells to block 42.
- `[UserObjects]` and `[ImmersedIGA]`: the volume weights and the surface quadrature use the same
  classifier and the same physical domain.
- `[DGKernels]`: the ghost penalty acts on the faces of the cut cells.
- `[DiracKernels]`: Nitsche's method imposes the Dirichlet data on the surface.
- `[Executioner]`: `EIGHTH` gives the five Gauss points per direction that degree 2 needs on cut
  cells.

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i max-height=none id=flower-input caption=Complete input of the `flower` test.

Kernels, materials and postprocessors stay off the `spline_nodes` block of control points. Block
restrictions that name the physical cells include the cut block. The faces exposed by the deleted
cells are not part of the geometry; boundary data belong on the immersed surface only.

## Choosing the parameters

!table id=immersed-parameters caption=Defaults.
| Object | Parameter | Default | Note |
| :- | :- | :- | :- |
| `[ImmersedIGA]` | [!param](/ImmersedIGA/ImmersedIGAAction/volume_quadrature) | `moments` | `indicator` works on any background, at lower accuracy. |
| `[ImmersedIGA]` | [!param](/ImmersedIGA/ImmersedIGAAction/outside_factor) | $10^{-10}$ | Must be positive. |
| [ImmersedNitscheBC](ImmersedNitscheBC.md) | [!param](/DiracKernels/ImmersedNitscheBC/penalty) | 20 | Scalar problems. The symmetric form lost stability below 10 to 20 for linear and quadratic splines. |
| `[ImmersedFlowWall]` | [!param](/ImmersedFlowWall/ImmersedFlowWallAction/penalty) | 160 | Flow walls. On a 3D Stokes sphere, 20 gave 2 to 3 times the wall slip of 160. |
| [ImmersedNitscheBC](ImmersedNitscheBC.md) | [!param](/DiracKernels/ImmersedNitscheBC/formulation) | `nonsymmetric` | Flow walls use `symmetric`. |
| [ImmersedDerivativeJump](ImmersedDerivativeJump.md) | [!param](/DGKernels/ImmersedDerivativeJump/ghost_penalty) | 0.01 | Without a ghost penalty a quadratic flow case failed to converge. |
| [ImmersedDerivativeJump](ImmersedDerivativeJump.md) | [!param](/DGKernels/ImmersedDerivativeJump/second_ghost_penalty) | 0.001 | The only active term for quadratic splines. |

The stability threshold of the symmetric form is set by the constant of the discrete trace
inequality. It grows like $p^2$ for a $C^0$ element of degree $p$ [!citep](warburton2003constants);
explicit bounds for spline spaces are given by [!cite](evans2013explicit). The measured threshold did
not grow from degree 1 to degree 2. The length $h$ in the penalty is the largest vertex distance of
the cell, which is the diagonal on a Cartesian grid. The thresholds 10 to 20 and the defaults 20 and
160 refer to this diagonal; on a uniform grid it is $\sqrt{2}$ (2D) or $\sqrt{3}$ (3D) times the
edge length that the ghost penalty uses.

## Requirements

- The default volume rule and surface partitioning need affine, axis aligned `QUAD4`, `QUAD9`,
  `HEX8` or `HEX27` cells, Lagrange or B-spline, and a tensor Gauss rule.
- In 3D the moment rule needs a closed `TRI3` surface and a
  [PointInPolyhedronCheckUO](PointInPolyhedronCheckUO.md) with
  `point_containment_method = fixed_x_ray`.
- The surface is static, and the variables are continuous finite element variables. The block stops
  with an error when finite volume variables are present, or when AD objects run on a displaced
  mesh.
- [!param](/ImmersedIGA/ImmersedIGAAction/outside_factor) is positive, because the ghost penalty
  divides by the indicator.
- Classifiers derived from `ThreadedGeneralUserObject` need one thread per rank; the mesh based
  [PointInPolyhedronCheckUO](PointInPolyhedronCheckUO.md) supports several.
- MOOSE merges surface points closer than 1e-6, so features near that size lose quadrature points.
- Restart and recovery are not supported.

## Notes

- On other backgrounds, `volume_quadrature = indicator` and `partition_on_grid = false` work at
  lower accuracy. The cells need not be uniform.
- The surface may consist of several closed pieces. A point is inside when a ray from it crosses
  the surface an odd number of times, so a closed piece inside another bounds a cavity.
- The rules integrate the faceted surface exactly, so the geometry error is the faceting error.

## Dirichlet data on spline control points

A nodal condition such as [DirichletBC](DirichletBC.md) on a spline variable sets control point
values. These reproduce linear data but not quadratic data, which limits degree 2 to second order.
For open uniform knots with span $h$, give each control point the data minus $h^2/8$ times the
second derivative of the data in every direction in which the point is not an end point. Data on the
immersed surface need no correction, because [ImmersedNitscheBC](ImmersedNitscheBC.md) imposes them
weakly.

## Verification

!table id=immersed-orders caption=Observed convergence orders of the `flower` test, between meshes with the given number of cells per direction. The optimal orders for quadratic splines are 3, 2 and 2.
| Error | 8 to 16 cells | 16 to 32 cells |
| :- | :- | :- |
| $L^2$ | 3.1 | 2.9 |
| $H^1$ seminorm | 2.1 | 2.0 |
| Normal gradient on the surface | 2.2 | 2.2 |

The tests in `modules/immersed_boundary_method/test/tests` check:

- convergence: the `flower` tests solve the example on 8, 16 and 32 cells per direction.
  `check_flower.py` integrates the error over the exact polygon and computes the orders in
  [immersed-orders].
- time integration: the `transient` test solves the example with the solution
  $\sin t \cos 2x \sin 3y$ and BDF2. In a time step study at 64 cells per direction, the $L^2$ error at $t = 1$
  converged with orders 2.05 ($\Delta t$ from 0.1 to 0.05) and 1.89 (0.05 to 0.025).
- exact geometry: the `torus` test integrates the volume and area of a triangulated torus. A
  coordinate ray in its plane that passes through the hole meets the surface four times, which tests
  the parity counting. It reproduces a linear field to roundoff with Nitsche's
  method as the only boundary condition. The tetrahedron tests and a unit test check the volumes and moments
  of 3D cut cells.
- Nitsche variants: the `nitsche` tests reproduce a linear field with the nonsymmetric, symmetric
  and tensor forms and in axisymmetric coordinates.
- measures: `measures.i` checks that the ordinary and AD measures agree and that the neighbor
  volume of a cut face is weighted.

A 3D study outside the test suite solved Stokes flow past a sphere, with the exact solution
prescribed on the box and penalty 160. The sphere was placed at four positions relative to the grid.
For linear splines the velocity error converged with orders 1.64, 1.76, 1.82 and 1.85 from 4 to 12
cells per diameter; for quadratic splines with orders 3.6 and 4.3 from 4 to 8 cells per diameter. On the finest
meshes it changed by less than 2% (linear) and 10% (quadratic) between positions. The quadratic
drag error fell from 5.7% to 0.24%.

## Objects

- [ImmersedIGAAction](ImmersedIGAAction.md): the `[ImmersedIGA]` block.
- [BSplineBoxMeshGenerator](BSplineBoxMeshGenerator.md) and
  [FictitiousElementDeletionGenerator](FictitiousElementDeletionGenerator.md): background mesh.
- [ImmersedSurfaceQuadrature](ImmersedSurfaceQuadrature.md) and
  [ImmersedSurfaceArea](ImmersedSurfaceArea.md): surface rule and its measure.
- [ImmersedNitscheBC](ImmersedNitscheBC.md), [ImmersedFluxBC](ImmersedFluxBC.md) and
  [ImmersedAdvectiveFluxBC](ImmersedAdvectiveFluxBC.md): scalar boundary conditions.
- [ImmersedDerivativeJump](ImmersedDerivativeJump.md): ghost penalty.
- [ImmersedINSWall](ImmersedINSWall.md), [ImmersedINSPressureTraction](ImmersedINSPressureTraction.md)
  and the [ImmersedFlowWall](syntax/ImmersedFlowWall/index.md) block: incompressible flow walls.
