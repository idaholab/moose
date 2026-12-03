# Vortex

The single vortex of [!cite](quezada2019monolithic) is a classic, challenging benchmark. A bubble of
radius 0.15 at $(0.5, 0.75)$ in $\Omega = [0,1]^2$ is carried by

!equation
\vec{v} = \left(-\sin^2(\pi x)\sin(2\pi y), \sin(2\pi x)\sin^2(\pi y)\right)\sin(2\pi t / T),

with $T = 8$. The vortex stretches the bubble into a filament until $t = 4$, when it is on average
0.022 wide, 1.4 elements of the 64 by 64 mesh. The flow then reverses, and at $t = 8$ the bubble
should return to its original position and shape. The input files are in
`modules/level_set/examples/vortex`. The [mesh convergence example](level_set/example_convergence.md)
compares the three methods with the published results on three meshes.

`vortex.i` solves the level set equation alone, in its conservative form, with $\epsilon = 0.75h$.

!listing modules/level_set/examples/vortex/vortex.i block=/Kernels
         id=vortex_plain link=False
         caption=The kernels of `vortex.i`.

`vortex_reinit.i` adds SUPG stabilization and re-initializes $u_h$ after each time step as in the
[circle example](level_set/example_circle.md), here with $\epsilon = h/2$.

!listing modules/level_set/examples/vortex/vortex_reinit.i block=/Kernels MultiApps
         id=vortex_reinit link=False
         caption=The kernels and re-initialization sub-application of `vortex_reinit.i`.

!listing modules/level_set/examples/vortex/vortex_reinit_sub.i block=/Kernels UserObjects
         id=vortex_reinit_sub link=False
         caption=The kernels and interface normal of `vortex_reinit_sub.i`.

`vortex_monolithic.i` solves the monolithic conservative level set of [!cite](quezada2019monolithic),
with $\epsilon = 1.5h$ and four fixed-point iterations per step for the normal at the middle of the
step (see [LevelSetDistancePenalty](/LevelSetDistancePenalty.md)).

!listing modules/level_set/examples/vortex/vortex_monolithic.i block=FunctorMaterials UserObjects /Kernels Executioner
         id=vortex_monolithic link=False
         caption=The velocity, interface normal, kernels and executioner of `vortex_monolithic.i`.

## Results

!table id=vortex_results caption=The error of each method on the 64 by 64 mesh: the area where the
       computed and exact bubbles differ (% of the bubble's area) when it is most stretched and when
       it has returned, the change in the computed area at $t = 8$ and its largest change (%), and the
       range of $u_h$ (not given for the monolithic method, whose $u_h$ is a distance).
| Method | Error, $t = 4$ | Error, $t = 8$ | Area change | Largest area change | Range of $u_h$ |
| :- | -: | -: | -: | -: | :-: |
| Level set | 28.1 | 0.2 | 0.00 | 3.95 | $-0.99$ to 1.55 |
| SUPG and reinitialization | 53.7 | 17.7 | 0.27 | 19.8 | $-0.04$ to 1.07 |
| Monolithic | 26.8 | 23.2 | $-0.01$ | 7.38 | - |

!media level_set/example_vortex_area.png
       id=vortex_area
       style=width:60%;margin-left:auto;margin-right:auto;
       caption=The change in the area of the computed bubble. The dotted line marks $t = 4$.

The level set equation alone follows the filament, though $u_h$ oscillates from $-0.99$ to 1.55.
Galerkin with Crank-Nicolson is nearly reversible, so it returns the bubble almost exactly; the return
alone says little about how well a method follows the filament. With reinitialization, the restored
profile, about three elements wide, is wider than the filament, which breaks into droplets by $t = 4$
and returns as a ragged bubble, 17.7% off. The monolithic method keeps the filament whole except its
thinnest part, the tail, and is the closest of the three at $t = 4$, 26.8% off. The tail falls below
the zero contour, so the bubble returns 23.2% off.

!bibtex bibliography
