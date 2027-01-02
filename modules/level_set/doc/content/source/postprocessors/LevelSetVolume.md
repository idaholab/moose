# LevelSetVolume

This [Postprocessor](/Postprocessors/index.md) computes the area or volume of the inside or outside of a
level set contour. For a variable $u$ and a threshold $c$ (`threshold`, 0 by default), `location`
selects the set

\begin{equation}
  \Omega_\text{inside} = \{\vec{x} : u(\vec{x}) \le c\}, \qquad
  \Omega_\text{outside} = \{\vec{x} : u(\vec{x}) > c\},
\end{equation}
and the postprocessor returns its measure, with the coordinate system factor of the subdomain (1, $2\pi r$
or $4\pi r^2$ for Cartesian, axisymmetric or spherical coordinates), so the value is the area, volume or
revolved volume. Edges, triangles, quadrilaterals, tetrahedra and hexahedra are cut as below; other
elements, such as prisms and pyramids, add the fraction of their quadrature points in the set times
their volume.

## Computation

Each element is divided into $k^d$ lattice cells, where $d$ is the dimension of the element and $k$ is
`subdivisions`, by default the order of the variable (1 for first order, 2 for second order, so that
the nodes between the corners of a second-order element are used). Each cell is cut into simplices
(segments, triangles or tetrahedra) by the Kuhn
(Freudenthal) triangulation: for each permutation $\pi$ of the axes, the simplex has vertices $v_0$, the
corner of the cell, and $v_{j+1} = v_j + e_{\pi_j}$. With $k = 1$ this gives two triangles for a
quadrilateral, six tetrahedra for a hexahedron and one simplex for an edge, triangle or tetrahedron. For
triangles and tetrahedra, the Kuhn simplices in the reference simplex
$0 \le a_0 \le \dots \le a_{d-1} \le k$ are mapped to the reference element, leaving $k^d$ simplices.

On each simplex the variable is interpolated linearly between its vertex values, using its shape
functions. The contour $u = c$ is then a point, line or plane, and both sides are cut exactly. Let
$f_i = u_i - c$ be the vertex values, $P$ the vertices with $f > 0$ and $N$ the rest. On the edge
between $p \in P$ and $n \in N$ the contour crosses at

\begin{equation}
  \vec{x}_{pn} = \vec{X}_p + t_{pn}\left(\vec{X}_n - \vec{X}_p\right), \qquad
  t_{pn} = \frac{f_p}{f_p - f_n},
\end{equation}
and the measure $|\cdot|$ of the outside region is

\begin{equation}
  |\Omega_\text{outside}| =
  \begin{cases}
    0 & P = \emptyset \\
    |\text{simplex}| & N = \emptyset \\
    \left|\left\{\vec{X}_p\right\} \cup \left\{\vec{x}_{pn}\right\}_{n \in N}\right| & |P| = 1 \\
    |\text{simplex}| - \left|\left\{\vec{X}_n\right\} \cup \left\{\vec{x}_{pn}\right\}_{p \in P}\right| & |N| = 1,\ |P| \ge 2 \\
    |\vec{X}_{p_1}\vec{X}_{p_2}\vec{x}_{21}\vec{x}_{22}| + |\vec{X}_{p_1}\vec{x}_{11}\vec{x}_{12}\vec{x}_{22}| + |\vec{X}_{p_1}\vec{x}_{11}\vec{x}_{22}\vec{x}_{21}| & |P| = |N| = 2
  \end{cases}
\end{equation}
where $\vec{x}_{ij} = \vec{x}_{p_i n_j}$. The last case is a tetrahedron cut into a prism, which is split
into three tetrahedra. The inside is the simplex less the outside, and the postprocessor sums over all
simplices. The coordinate system factor is the mean of its vertex values on triangles and tetrahedra,
which is exact because it is linear, and Simpson's rule on edges, which is exact for the spherical
factor too.

## Accuracy

The cut is exact for a first-order variable on triangles and tetrahedra in every coordinate system.
On quadrilaterals and hexahedra it cuts the linear interpolant on each element's simplices, which
differs from the bilinear or trilinear variable. For those, and for higher-order variables, the
contour is curved within an element, and raising `subdivisions` follows it more closely.

The input below computes the area of a disk of radius 0.25 (where the signed distance function is above
zero, so `location = outside`) and the volume of a sphere of the same radius, on 16 elements in each
direction, from the signed distance function interpolated at the nodes. The table gives the outside
value for one and for four subdivisions. The inside and outside sum to the area or volume of the domain.

!listing modules/level_set/test/tests/postprocessors/level_set_volume/level_set_volume.i block=Postprocessors

| Test | Element | Exact | `subdivisions = 1` | `subdivisions = 4` |
| - | - | - | - | - |
| `quad` | QUAD4 | 0.196350 | 0.194326 (-1.03%) | 0.194280 (-1.05%) |
| `tri` | TRI3 | 0.196350 | 0.194326 (-1.03%) | 0.194326 (-1.03%) |
| `second_order` | QUAD9, second-order variable | 0.196350 | 0.194326 (-1.03%) | 0.196226 (-0.06%) |
| `hex` | HEX8 | 0.0654498 | 0.0633991 (-3.13%) | 0.0633964 (-3.14%) |
| `tet` | TET4 | 0.0654498 | 0.0646984 (-1.15%) | 0.0646984 (-1.15%) |
| `rz` | QUAD4, axisymmetric | 0.0654498 | 0.0644444 (-1.54%) | 0.0644168 (-1.58%) |

For the first-order variables the error is that of interpolating the distance function at the nodes,
which four subdivisions do not remove. For the second-order variable the interpolant follows the
distance function more closely inside each element, which `subdivisions = 4` captures and one
subdivision cannot, since it cuts the corner values only.

Edge, triangle, quadrilateral, tetrahedron and hexahedron elements are supported. Any other element type
is an error.

## Example Syntax

!listing modules/level_set/test/tests/reinitialization/parent.i block=Postprocessors remove=cfl

!syntax parameters /Postprocessors/LevelSetVolume

!syntax inputs /Postprocessors/LevelSetVolume

!syntax children /Postprocessors/LevelSetVolume
