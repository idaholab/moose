# Rotating Circle

A bubble of radius 0.15 at $(0, 0.5)$ in $\Omega = [-1,1]^2$, with $\epsilon = 0.03$, turns with the
velocity $\vec{v}=(4y,-4x)$ and returns to its original position at $t=\pi/2$. The mesh is 32 by 32
elements refined twice, so the bubble's radius spans 9.6 elements of size $h = 1/64$. The input files
are in `modules/level_set/examples/rotating_circle`.

`circle_rotate.i` solves the level set equation alone (see [Theory](/level_set/theory.md)). The flow
enters through half of each side, where the equation needs $u_h$; the bubble never comes near the
walls, so $u_h = 0$ on all of them.

!listing modules/level_set/examples/rotating_circle/circle_rotate.i block=Kernels BCs
         id=rotate_plain link=False
         caption=The kernels and boundary conditions of `circle_rotate.i`.

```bash
cd ~/projects/moose/modules/level_set/examples/rotating_circle
../../level_set-opt -i circle_rotate.i
```

`circle_rotate_parent.i` adds SUPG stabilization and a re-initialization sub-application, with
[Transfers](/Transfers/index.md) that copy $u_h$ to and from it. The sub-application solves the original
formulation of [!cite](olsson2005conservative) with the continuous normal of
[LevelSetNodalNormal](/LevelSetNodalNormal.md), in pseudo time steps of 0.003, up to 100, until
[LevelSetOlssonTerminator](/LevelSetOlssonTerminator.md) detects a steady state.

!listing modules/level_set/examples/rotating_circle/circle_rotate_parent.i block=Kernels MultiApps
         id=rotate_reinit link=False
         caption=The kernels and re-initialization sub-application of `circle_rotate_parent.i`.

!listing modules/level_set/examples/rotating_circle/circle_rotate_sub.i block=Kernels Problem UserObjects
         id=rotate_reinit_sub link=False
         caption=The kernels, problem, interface normal and terminator of `circle_rotate_sub.i`.

`circle_rotate_monolithic.i` solves the monolithic conservative level set of
[!cite](quezada2019monolithic), with $\epsilon = 1.5h$. A boundary condition completes the advection
where the flow crosses the boundary.

!listing modules/level_set/examples/rotating_circle/circle_rotate_monolithic.i block=FunctorMaterials BCs UserObjects Kernels
         id=rotate_monolithic link=False
         caption=The velocity, boundary condition, interface normal and kernels of `circle_rotate_monolithic.i`.

## Results

!table id=rotate_results caption=The error of each method: the area where the computed and exact
       bubbles differ (% of the bubble's area), the change in the computed area at $t = \pi/2$ and its
       largest change (%), and the range of $u_h$ (not given for the monolithic method, whose $u_h$
       is a distance).
| Method | Error, $t = \pi/4$ | Error, $t = \pi/2$ | Area change | Largest area change | Range of $u_h$ |
| :- | -: | -: | -: | -: | :-: |
| Level set | 1.1 | 2.0 | $-0.14$ | 0.14 | 0.00 to 0.99 |
| SUPG and reinitialization | 3.1 | 6.2 | 0.13 | 0.24 | 0.00 to 0.99 |
| Monolithic | 1.1 | 1.3 | $-0.15$ | 0.16 | - |

!media level_set/example_rotate_area.png
       id=rotate_area
       style=width:60%;margin-left:auto;margin-right:auto;
       caption=The change in the area of the computed bubble.

Rotation carries the bubble without deforming it, so every method returns it within a few percent
and keeps its area within 0.25%. The monolithic method returns it within 1.3% and the level set
equation alone within 2.0%. With SUPG and reinitialization the bubble lags by half an element and
returns 6.2% off.

!bibtex bibliography
