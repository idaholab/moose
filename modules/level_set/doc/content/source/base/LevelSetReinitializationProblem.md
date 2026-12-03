# LevelSetReinitializationProblem

This object specializes the MOOSE problem object with a custom call that resets the simulation to its
initial state, so that the level set reinitialization step can be repeated. The
[LevelSetReinitializationMultiApp](/LevelSetReinitializationMultiApp.md) object requires that the
sub-application uses the [LevelSetReinitializationProblem](#).

## Example Syntax

The [LevelSetReinitializationProblem](#) is set with the `type` parameter in the [Problem](Problem/index.md) block of the
input file.

!listing modules/level_set/test/tests/transfers/markers/single_level/sub.i block=Problem

!syntax parameters /Problem/LevelSetReinitializationProblem

!syntax inputs /Problem/LevelSetReinitializationProblem

!syntax children /Problem/LevelSetReinitializationProblem
