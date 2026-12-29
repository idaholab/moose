# ImmersedFlowWallAction

!syntax description /ImmersedFlowWall/ImmersedFlowWallAction

## Overview

`ImmersedFlowWallAction` builds the `[ImmersedFlowWall]` blocks. The
[ImmersedFlowWall system page](syntax/ImmersedFlowWall/index.md) lists the objects it creates, gives
the weak form and explains the choice of parameters.

## Example input syntax

In this example, the action creates the wall of a stationary cylinder for the velocity components
`ux` and `uy` and the pressure `p`:

!listing modules/combined/test/tests/immersed_boundary_method/cylinder.i block=ImmersedFlowWall

!syntax parameters /ImmersedFlowWall/ImmersedFlowWallAction
