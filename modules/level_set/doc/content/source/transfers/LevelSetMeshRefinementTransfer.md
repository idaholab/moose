# LevelSetMeshRefinementTransfer

When solving the level set equation performing reinitialization of the level set variable is often required
to maintain its conservative or signed distance characteristics. Within MOOSE the reinitialization step of the solve
is handled using the [MultiApp](/MultiApps/index.md) system.

To allow for the sub-application that is performing the reinitialization to use the adapted mesh of the parent
application the mesh adaptivity information must be transferred from the parent application to the sub-application,
this transfer is performed by the [LevelSetMeshRefinementTransfer](#).

The transfer also refines the sub-application during the initial adaptivity of the parent application
(`initial_steps` in the [Adaptivity](Adaptivity/index.md) block): each initial cycle copies the marker and refines the
sub-application once, so the two meshes remain identical. Because a single marker is transferred, the
[!param](/Transfers/LevelSetMeshRefinementTransfer/source_variable) marker must be both the `marker` and the
`initial_marker` of the parent application.

!listing modules/level_set/test/tests/transfers/markers/initial_adaptivity/parent.i block=Adaptivity

## Example Syntax

!listing modules/level_set/test/tests/transfers/markers/multi_level/parent.i block=Transfers

!syntax parameters /Transfers/LevelSetMeshRefinementTransfer

!syntax inputs /Transfers/LevelSetMeshRefinementTransfer

!syntax children /Transfers/LevelSetMeshRefinementTransfer
