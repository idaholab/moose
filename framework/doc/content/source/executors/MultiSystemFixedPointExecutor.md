# MultiSystemFixedPointExecutor

## Overview

`MultiSystemFixedPointExecutor` runs a multi-system fixed point iteration. Each iteration does
these steps:

1. Print the iteration number and call `preIteration` on the
   [!param](/Executors/MultiSystemFixedPointExecutor/convergence) object.
2. Store the solution of each system that needs its previous iteration.
3. Run the executors in [!param](/Executors/MultiSystemFixedPointExecutor/inner_executors). The
   iteration stops at the first executor that does not converge.
4. Call the `FEProblemBase` `execute` and `outputStep` methods with `MULTISYSTEM_FIXED_POINT_ITERATION_END`.
5. Check the [Convergence](Convergence/index.md) object. The executor fails if the iteration
   diverges.

Without a [!param](/Executors/MultiSystemFixedPointExecutor/convergence) object, the executor does
one sweep and prints no iteration lines.

The inner executors can be of any type. A [SystemSolveExecutor.md] relaxes the solution of its
system against the solution before its solve, with its own
[!param](/Executors/SystemSolveExecutor/relaxation_factor).

[!param](/Executors/MultiSystemFixedPointExecutor/sweep_type) sets the order of one sweep over the N
inner executors:

- `multiplicative` runs the executors in order, 1 to N.
- `symmetric_multiplicative` then runs them in reverse order, N-1 to 1. The executor N does not
  run again, because its inputs have not changed.

## Example input syntax

!listing test/tests/executors/fixed_point/mixed_systems.i block=Executors

!syntax parameters /Executors/MultiSystemFixedPointExecutor

!syntax inputs /Executors/MultiSystemFixedPointExecutor

!syntax children /Executors/MultiSystemFixedPointExecutor
