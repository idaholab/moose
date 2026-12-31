# SteadyExecutor

## Overview

`SteadyExecutor` sets up the problem in its `init()` step. Its run then does these steps:

1. Output the initial condition.
2. Do `FEProblemBase` `execute` and `outputStep` on `TIMESTEP_BEGIN`.
3. Run each executor in [!param](/Executors/SteadyExecutor/inner_executors) in order. The run stops
   at the first executor that does not converge.
4. If all inner executors converged, call `FEProblemBase` `execute` and `outputStep` on `TIMESTEP_END`.
5. Same as 4. but with the execution flag to set `FINAL`.

The output uses time step 0 for the initial condition and time step 1 after executor execution, as the
[Steady.md] executioner does. `SteadyExecutor` does no mesh adaptivity and nor does it execute
MultiApps.

## Example input syntax

!listing test/tests/executors/steady/steady.i block=Executors

!syntax parameters /Executors/SteadyExecutor

!syntax inputs /Executors/SteadyExecutor

!syntax children /Executors/SteadyExecutor
