# LevelSetMeshRefinementTransfer

When solving the level set equation, the level set variable is often reinitialized to maintain its
conservative or signed distance characteristics. In MOOSE the reinitialization step is handled by the
[MultiApp](/MultiApps/index.md) system.

For the reinitialization sub-application to use the adapted mesh of the parent application, the mesh
adaptivity information must be transferred from the parent to the sub-application. The
[LevelSetMeshRefinementTransfer](#) performs this transfer.

The transfer also refines the sub-application during the initial adaptivity of the parent application
(`initial_steps` in the [Adaptivity](syntax/Adaptivity/index.md) block): each initial cycle copies the marker and refines the
sub-application once, so the two meshes remain identical. Because a single marker is transferred, the
[!param](/Transfers/LevelSetMeshRefinementTransfer/source_variable) marker must be both the `marker` and the
`initial_marker` of the parent application.

!listing modules/level_set/test/tests/transfers/markers/initial_adaptivity/parent.i block=Adaptivity

## Example Syntax

!listing modules/level_set/test/tests/transfers/markers/multi_level/parent.i block=Transfers

!syntax parameters /Transfers/LevelSetMeshRefinementTransfer

!syntax inputs /Transfers/LevelSetMeshRefinementTransfer

!syntax children /Transfers/LevelSetMeshRefinementTransfer
