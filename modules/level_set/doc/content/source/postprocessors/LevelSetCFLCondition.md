# LevelSetCFLCondition

This postprocessor computes the minimum time step from the Courant-Friedrichs-Lewy (CFL) condition, defined as

\begin{equation}
C = \Delta t \sum_{i=1}^{n}\frac{v_{x_i}}{\Delta x_i} \leq C_{max},
\end{equation}
where $C$ is the Courant number, $C_{max}$ is the maximum allowed Courant number, $v$ is the magnitude of
the velocity, $\Delta t$ is the time step, $\Delta x$ is the interval distance, and $i$ indexes the $x$,
$y$ and $z$ components in three dimensions.

The `LevelSetCFLCondition` postprocessor estimates $C$ on each element $e$ from the magnitude of the maximum
velocity across the element's quadrature points ($v_{max,e}$) and the element's minimum length ($h_e$):

\begin{equation}
C_e = \frac{v_{max,e}\Delta t}{h_e} \leq C_{max}.
\end{equation}

With $C_{max} = 1$, the maximum allowable time step is the smallest over all elements:

\begin{equation}
\Delta t \leq \min_e \frac{h_e}{v_{max,e}}.
\end{equation}

The time step is recomputed from the current velocity and mesh each time the postprocessor executes, so it
grows as the flow slows or the mesh coarsens. Where the velocity vanishes everywhere, as when a reversing
flow turns around, the time step is unbounded. Limit it with the `dtmax` parameter of the
[Transient](Transient.md) executioner.

## Example Syntax

The [LevelSetCFLCondition](#) is added to the input file in the [`Postprocessors`](/Postprocessors/index.md) block
as follows.

!listing modules/level_set/test/tests/reinitialization/parent.i block=Postprocessors remove=area

and it sets the time step within the [TimeStepper](/TimeStepper/index.md) block. A `scale` factor applied to the
computed time step keeps the simulation below the time step limit.

!listing modules/level_set/test/tests/reinitialization/parent.i block=Executioner

!syntax parameters /Postprocessors/LevelSetCFLCondition

!syntax inputs /Postprocessors/LevelSetCFLCondition

!syntax children /Postprocessors/LevelSetCFLCondition
