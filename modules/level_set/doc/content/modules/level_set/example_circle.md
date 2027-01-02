# Constant Velocity Circle

A circle of radius 0.15 at the center of the periodic unit square moves with the constant velocity
$\vec{v} = (3, 3)$. It crosses the square three times by $t = 1$, so it should end where it started,
unchanged. The mesh is 64 by 64 elements; set `n` on the command line to refine it. The input files
are in `modules/level_set/examples/circle`.

## Input

`circle.i` solves the level set equation alone (see [Theory](/level_set/theory.md)). Its unknown,
`phi`, starts as a [LevelSetOlssonBubble](/LevelSetOlssonBubble.md) with
$\epsilon = 0.75h$, and the auxiliary vector variable `velocity` holds the velocity. The kernels are
[TimeDerivative](/TimeDerivative.md) and [LevelSetAdvection](/LevelSetAdvection.md).
[LevelSetVolume](/LevelSetVolume.md) reports the area of the circle, where $u_h > 0.5$
(`location = outside`), and the time step is
0.8 of the [LevelSetCFLCondition](/LevelSetCFLCondition.md) step, with Crank-Nicolson time
integration.

!listing modules/level_set/examples/circle/circle.i block=Functions BCs Kernels Postprocessors Executioner
         id=circle_input link=False
         caption=The initial condition, boundary conditions, kernels, postprocessors and executioner of `circle.i`.

```bash
cd ~/projects/moose/modules/level_set/examples/circle
../../level_set-opt -i circle.i
```

## Other Methods

`circle_reinit.i` adds SUPG stabilization and, after each time step, re-initializes $u_h$ with the
modified method of [!cite](olsson2007conservative) in a sub-application. The sub-application takes one
pseudo time step of $\epsilon/2$ with the continuous normal of
[LevelSetNodalNormal](/LevelSetNodalNormal.md).

!listing modules/level_set/examples/circle/circle_reinit.i block=/Kernels MultiApps
         id=circle_reinit link=False
         caption=The kernels and re-initialization sub-application of `circle_reinit.i`.

!listing modules/level_set/examples/circle/circle_reinit_sub.i block=/Kernels UserObjects
         id=circle_reinit_sub link=False
         caption=The kernels and interface normal of `circle_reinit_sub.i`.

`circle_monolithic.i` solves the monolithic conservative level set of [!cite](quezada2019monolithic),
with $\epsilon = 1.5h$. Its unknown is a signed distance, positive inside the circle.

!listing modules/level_set/examples/circle/circle_monolithic.i block=FunctorMaterials UserObjects /Kernels
         id=circle_monolithic link=False
         caption=The velocity, interface normal and kernels of `circle_monolithic.i`.

## Results

[circle_results] scores each method by the area where the computed and exact circles differ and by
the change in the area inside the front.

!table id=circle_results caption=The error of each method on the 64 by 64 mesh: the area where the
       computed and exact circles differ (% of the circle's area), the change in the computed area at
       the end and its largest change (%), and the range of $u_h$ (not given for the monolithic
       method, whose $u_h$ is a distance).
| Method | Error, $t = 0.5$ | Error, $t = 1$ | Area change | Largest area change | Range of $u_h$ |
| :- | -: | -: | -: | -: | :-: |
| Level set | 12.1 | 18.7 | $-1.01$ | 2.40 | $-0.32$ to 1.23 |
| SUPG and reinitialization | 1.9 | 3.0 | 0.32 | 0.33 | 0.00 to 1.00 |
| Monolithic | 5.2 | 7.6 | $-0.34$ | 0.53 | - |

!media level_set/example_circle_area.png
       id=circle_area
       style=width:60%;margin-left:auto;margin-right:auto;
       caption=The change in the area of the computed circle.

The circle's diameter spans about 19 elements. The level set equation alone oscillates and returns
the circle 18.7% off. With SUPG and reinitialization, $u_h$ stays within 0 to 1 and the circle
returns within 3.0%. The monolithic method returns it within 7.6%. Both keep the area within 0.53%
throughout.

!bibtex bibliography
