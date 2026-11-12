# LevelSetCFLCondition

Computes the minimum timestep based on the Courant-Friedrichs-Lewy (CFL) condition. The CFL condition, is defined as

\begin{equation}
C = \Delta t \sum_{i=1}^{n}\frac{u_{x_i}}{\Delta x_i} \leq C_{max},
\end{equation}
where $C$ is the Courant number, $C_{max}$ is the maximum allowed Courant number, $u$ is the magnitude of the velocity, $\Delta t$ is the time step, and $\Delta x$ is
the interval distance, and $i$, in three dimensions, represents the index for the $x$, $y$, and $z$ components.

The `LevelSetCFLCondition` postprocessor estimates $C$ on each element $e$ from the magnitude of the maximum
velocity across the element's quadrature points ($u_{max,e}$) and the element's minimum length ($h_e$):

\begin{equation}
C_e = \frac{u_{max,e}\Delta t}{h_e} \leq C_{max}.
\end{equation}

Finally, assuming that $C_{max} = 1$ the maximum allowable Courant number, the maximum allowable timestep is the
smallest over all elements:

\begin{equation}
\Delta t \leq \min_e \frac{h_e}{u_{max,e}}.
\end{equation}

The timestep is recomputed from the current velocity and mesh each time the postprocessor executes, so it grows
as the flow slows or the mesh coarsens. Where the velocity vanishes everywhere, as at the reversal of a vortex
whose speed varies as $\cos(\pi t / T)$, the timestep is unbounded; limit it with the `dtmax` parameter of the
[Transient](Transient.md) executioner.

## Example Syntax

The [LevelSetCFLCondition](#) is added to the input file in the [`Postprocessors`](/Postprocessors/index.md) block
as follows.

!listing modules/level_set/test/tests/reinitialization/parent.i block=Postprocessors remove=area

and it is designed to work to set the timestep within the [TimeStepper](/TimeStepper/index.md) block. Also, notice
that at this point is possible to apply a "scaling" factor to the computed timestep to allow the simulation to operate
at some level below the timestep limitation.

!listing modules/level_set/test/tests/reinitialization/parent.i block=Executioner

!syntax parameters /Postprocessors/LevelSetCFLCondition

!syntax inputs /Postprocessors/LevelSetCFLCondition

!syntax children /Postprocessors/LevelSetCFLCondition
