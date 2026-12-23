# SWECFLTimeStepSize

!syntax description /Postprocessors/SWECFLTimeStepSize

The time step is

\begin{equation}
\Delta t = C \min_{K} \frac{\ell_K}{|\mathbf{u}_K| + \sqrt{g h_K}}, \qquad \ell_K = \frac{2 |K|}{|\partial K|},
\end{equation}

where the minimum is taken over the wet cells $K$, $\ell_K$ is twice the volume of the cell divided by
its surface, $\mathbf{u}_K$ the velocity, $h_K$ the water depth,
$g$ the gravitational acceleration and $C$ the Courant number
[!param](/Postprocessors/SWECFLTimeStepSize/cfl). The length $\ell_K$ is the cell size in one dimension, half the
edge of a square and the radius of the inscribed circle of a triangle, so the same Courant number
is stable on all of them. Cells with $h \le$
[!param](/Postprocessors/SWECFLTimeStepSize/dry_depth) are skipped. If every cell is dry the
postprocessor returns the largest representable number, so the time step should then be bounded
by the time stepper.

The postprocessor is executed on `INITIAL` and `TIMESTEP_END` and is meant to set the time step
of an explicit time integration through [PostprocessorDT.md].

!syntax parameters /Postprocessors/SWECFLTimeStepSize

!syntax inputs /Postprocessors/SWECFLTimeStepSize

!syntax children /Postprocessors/SWECFLTimeStepSize
