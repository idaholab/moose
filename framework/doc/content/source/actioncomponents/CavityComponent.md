# CavityComponent

!syntax description /ActionComponents/CavityComponent

The `CavityComponent` is a simple [ActionComponent.md] which encloses one or more other components.
Its mesh is formed from the tetrahedralization of the domain between a surface mesh, created or loaded using
mesh generators in the `[Mesh]` block, and the components.
It automatically stitches the newly created mesh onto the starting mesh.

Because it is stitched onto them, the `CavityComponent` joins the components it encloses in a group of
connected components, which share a single mesh. Other components query that group to find the mesh
generator holding the combined mesh, so that they stitch onto the combined mesh rather than onto one
member of the group.

The `CavityComponent` mainly relies on the [XYZDelaunayGenerator.md] to create the mesh in 3D and the [XYDelaunayGenerator.md] in 2D.
It offers the following options:

- the target element volume (area in 2D) can be set using the [!param](/ActionComponents/CavityComponent/target_element_volume) parameter
- the enclosing mesh can be automatically recentered using a [TransformGenerator.md]'s `TRANSLATE_CENTER` option using the [!param](/ActionComponents/CavityComponent/recenter_enclosing_surface_mesh_to) parameter
- extruded boundary layers can be added inside the cavity mesh using [!param](/ActionComponents/CavityComponent/n_boundary_layers) parameter.

!alert note
In 3D, when the component mesh is made of hexahedrals, we need to form a transition layer to be able to stitch to the cavity's tetrahedral elements. This transition layer is only created when boundary layers are requested. Without [!param](/ActionComponents/CavityComponent/n_boundary_layers), the cavity instead uses the "surface" conversion option of the [XYZDelaunayTriangulator.md]. This converts the component surface itself into a mix of tetrahedrals and pyramids, so that it matches the cavity elements, and no transition layer is needed

This component inherits from the following interfaces:

- [ComponentPhysicsInterface.md]
- [ComponentMaterialPropertyInterface.md]
- [ComponentInitialConditionInterface.md]
- [ComponentBoundaryConditionInterface.md]

!syntax parameters /ActionComponents/CavityComponent

!syntax inputs /ActionComponents/CavityComponent

!syntax children /ActionComponents/CavityComponent
