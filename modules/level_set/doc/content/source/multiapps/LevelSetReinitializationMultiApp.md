# LevelSetReinitializationMultiApp

The LevelSetReinitializationMultiApp executes the reinitialization equation for the level set
solution. This [MultiApp](/MultiApps/index.md) object requires the sub-application to use the
[LevelSetReinitializationProblem](/LevelSetReinitializationProblem.md), which resets the pseudo
reinitialization time.

## Example Syntax

!listing modules/level_set/test/tests/reinitialization/parent.i block=MultiApps

!syntax parameters /MultiApps/LevelSetReinitializationMultiApp

!syntax inputs /MultiApps/LevelSetReinitializationMultiApp

!syntax children /MultiApps/LevelSetReinitializationMultiApp
