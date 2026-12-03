# LevelSetProblem

This object specializes the MOOSE problem object with a custom call to execute the transfers between
MultiApps, so that the mesh adaptivity of the parent application is applied to the sub-application. The
level set module uses it to let the parent application govern the mesh adaptivity of a sub-application
that performs level set reinitialization steps.

## Example Syntax

The [LevelSetProblem](#) is set with the `type` parameter in the [Problem](Problem/index.md) block of the
input file.

!listing modules/level_set/test/tests/transfers/markers/multi_level/parent.i start=[Problem] end=[Executioner]

!syntax parameters /Problem/LevelSetProblem

!syntax inputs /Problem/LevelSetProblem

!syntax children /Problem/LevelSetProblem
