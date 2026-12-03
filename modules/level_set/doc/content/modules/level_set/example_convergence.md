# Mesh Convergence

With a smooth exact solution, the $L_2$ error of the level set equation (see
[Theory](/level_set/theory.md)) should fall as $h^2$ with first-order elements and as $h^3$ with
second-order elements. This example checks both rates, then compares how the interface errors of the
three methods converge with the published results. The input files are in
`modules/level_set/examples/convergence`.

## Problem

The periodic unit square starts with $u(\vec{x}, 0) = \sin^2(\pi x)\sin^2(\pi y)$ and moves with the
constant velocity $\vec{v} = (1, 1)$, so the exact solution is

!equation
u(\vec{x}, t) = \sin^2(\pi (x - t))\sin^2(\pi (y - t)).

The run ends at $t = 0.5$. Time integration is Crank-Nicolson with $\Delta t = 0.5 h^{3/2}$, so its
$O(h^3)$ error stays below the spatial error of the second-order elements. The meshes are a 4 by 4
square refined uniformly up to three times. The SUPG cases add
[LevelSetTimeDerivativeSUPG](/LevelSetTimeDerivativeSUPG.md) and
[LevelSetAdvectionSUPG](/LevelSetAdvectionSUPG.md) to the active kernels.

!listing modules/level_set/examples/convergence/convergence.i block=Functions /Kernels Postprocessors Executioner
         id=convergence_input link=False
         caption=The exact solution, kernels, postprocessors and executioner of `convergence.i`.

## Results

!media level_set/example_convergence.png
       id=convergence_plot
       style=width:60%;margin-left:auto;margin-right:auto;
       caption=The $L_2$ error of the level set equation against the element size.

!table id=convergence_rates caption=The expected and observed convergence rates of the $L_2$ error,
       the observed rate fitted to the last three points.
| Elements | Method | Expected rate | Observed rate |
| :- | :- | -: | -: |
| QUAD4 | Level set | 2 | 2.10 |
| QUAD9 | Level set | 3 | 2.97 |
| QUAD4 | SUPG | 1.5 | 2.27 |
| QUAD9 | SUPG | 2.5 | 2.96 |

The level set equation alone converges at the expected rates. Theory guarantees SUPG only a rate of
$p + 1/2$ for elements of degree $p$; on this problem it matches the rate without SUPG with
second-order elements and is a little above $h^2$ with first-order elements.

```bash
cd ~/projects/moose/modules/level_set/examples/convergence
python test.py
```

## Interface Convergence of the Three Methods

The [vortex](/example_vortex.md) of [!cite](quezada2019monolithic), with $T = 8$, is solved by the
three methods on meshes of 40 by 40, 80 by 80 and 160 by 160 elements. The errors are those of eq. 34
of [!cite](quezada2019monolithic) at $t = T$: $LS_{err}$ is the $L_2$ error of the distance within
$2\epsilon$ of the interface (the RMS reading of eq. 34a, which matches the published values),
$VOF_{err}$ and $I_{err}$ are the $L_2$ and $L_1$ errors of the smoothed Heaviside function over the
length of the interface, $V_{err}$ is the relative change in the area inside the interface, and
$D_{err}$ is half the integral of $(|\nabla u_h| - 1)^2$. The table adds the shape error at $t = T/2$,
the area where the computed and exact shapes differ as a percentage of the shape's area: a reversing
flow undoes the error of a reversible scheme, such as Galerkin with Crank-Nicolson, so the error at
$T$ alone flatters the plain level set.

!table id=vortex_convergence caption=The interface errors at $t = T$ and the shape error at $t = T/2$ of the published monolithic method and of the three methods here, with the rates between successive meshes. The plain level set's $V_{err}$ is at round-off. Only the monolithic method's $u_h$ is a distance, so only it has a $D_{err}$.
| Method | Mesh | $LS_{err}$ | $VOF_{err}$ | $I_{err}$ | $V_{err}$ | $D_{err}$ | Shape at $T/2$ (%) |
| :- | :- | -: | -: | -: | -: | -: | -: |
| Published | 40 by 40 | 1.03e-1 | 2.45e-1 | 8.03e-2 | 4.16e-2 | 3.48e-3 | – |
| | 80 by 80 | 2.16e-2 | 1.05e-1 | 1.97e-2 | 8.48e-3 | 4.00e-4 | – |
| | 160 by 160 | 5.10e-3 | 3.85e-2 | 4.52e-3 | 1.76e-3 | 1.43e-4 | – |
| | rate | 2.25, 2.08 | 1.22, 1.45 | 2.03, 2.12 | 2.29, 2.27 | 3.12, 1.48 | – |
| Level set | 40 by 40 | 2.12e-3 | 4.04e-3 | 8.46e-4 | 2.58e-11 | – | 58.5 |
| | 80 by 80 | 1.05e-3 | 2.63e-3 | 3.97e-4 | 2.96e-12 | – | 19.0 |
| | 160 by 160 | 5.22e-4 | 1.81e-3 | 1.95e-4 | 7.22e-13 | – | 10.3 |
| | rate | 1.01, 1.01 | 0.62, 0.54 | 1.09, 1.03 | – | – | 1.62, 0.88 |
| SUPG and reinitialization | 40 by 40 | 5.35e-2 | 1.80e-1 | 4.51e-2 | 6.30e-3 | – | 89.5 |
| | 80 by 80 | 8.23e-3 | 4.83e-2 | 6.80e-3 | 3.63e-3 | – | 38.2 |
| | 160 by 160 | 2.40e-3 | 1.91e-2 | 1.58e-3 | 2.73e-3 | – | 8.06 |
| | rate | 2.70, 1.78 | 1.90, 1.34 | 2.73, 2.10 | 0.79, 0.41 | – | 1.23, 2.24 |
| Monolithic | 40 by 40 | 5.62e-2 | 1.88e-1 | 4.83e-2 | 1.31e-4 | 1.02e-3 | 61.7 |
| | 80 by 80 | 1.14e-2 | 6.89e-2 | 1.05e-2 | 7.41e-5 | 1.76e-4 | 15.8 |
| | 160 by 160 | 2.50e-3 | 2.27e-2 | 2.19e-3 | 1.75e-5 | 3.66e-5 | 4.95 |
| | rate | 2.30, 2.19 | 1.45, 1.60 | 2.20, 2.26 | 0.82, 2.08 | 2.54, 2.26 | 1.97, 1.67 |

The monolithic method has smaller errors than the published values on every mesh and in every column,
and its $I_{err}$ converges at a rate above two, as the published one does (2.20 and 2.26 against 2.03
and 2.12). SUPG with reinitialization converges in $I_{err}$ at 2.73 and 2.10, but its $V_{err}$ falls
only from 6.30e-3 to 2.73e-3. The plain level set has the smallest errors at $t = T$ on every mesh,
converging at about first order, but these come from the reversal: at $T/2$ its shape error on the
finest mesh, 10.3%, is twice the monolithic method's 4.95%.

The runs use `vortex.i`, `vortex_reinit.i` and `vortex_monolithic.i` with only the mesh changed,
`n = 40`, `80` or `160`:

```bash
cd ~/projects/moose/modules/level_set/examples/vortex
../../level_set-opt -i vortex_monolithic.i n=80
```

!bibtex bibliography
