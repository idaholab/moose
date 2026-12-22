# PinMeshGenerator

!syntax description /Mesh/PinMeshGenerator

## Overview

This object is designed to be used in the Reactor MeshGenerator workflow, which also consists of [`ReactorMeshParams`](ReactorMeshParams.md), [`AssemblyMeshGenerator`](AssemblyMeshGenerator.md), [`ControlDrumMeshGenerator`](ControlDrumMeshGenerator.md), and [`CoreMeshGenerator`](CoreMeshGenerator.md).

The `PinMeshGenerator` object generates square or hexagonal reactor geometry pin cell structures which may be combined into larger assembly structures using `AssemblyMeshGenerator`. The block IDs, external boundary ID, region IDs (e.g., materials), and reporting IDs (extra element integers identifying unique planes and pins, as described in [`PatternedCartesianMeshGenerator`](PatternedCartesianMeshGenerator.md) and [`PatternedHexMeshGenerator`](PatternedHexMeshGenerator.md) are automatically assigned once the user provides some basic information.

This pin may be extruded to three dimensions by setting [!param](/Mesh/PinMeshGenerator/extrude) to 'true', however such extruded pins cannot be used as input to `AssemblyMeshGenerator`. Instead, 2-D pins must be inputted to `AssemblyMeshGenerator` and [!param](/Mesh/AssemblyMeshGenerator/extrude) should be set to 'true' at the `AssemblyMeshGenerator` definition to extrude the assembly to 3-D.


The `PinMeshGenerator` object automates the use and functionality of the [`PolygonConcentricCircleMeshGenerator`](PolygonConcentricCircleMeshGenerator.md) and, if extruding to three dimensions, the [`AdvancedExtruderGenerator`](AdvancedExtruderGenerator.md) through the use of the `MeshSubgenerator` functionality and supporting functionality from [`TransformGenerator`](TransformGenerator.md), [`RenameBoundaryGenerator`](RenameBoundaryGenerator.md), and [`PlaneIDMeshGenerator`](PlaneIDMeshGenerator.md). In addition to the functionality of the `MeshGenerators` used, this object also automates block ID assignment and boundary ID and name assignment.

The `PinMeshGenerator` object adopts much of the existing input structure of [`PolygonConcentricCircleMeshGenerator`](PolygonConcentricCircleMeshGenerator.md) but uses parameters that are more typical for reactor design. Setting [!param](/Mesh/PinMeshGenerator/homogenized) to true generates a homogenized pin structure that calls [`SimpleHexagonGenerator`](SimpleHexagonGenerator.md). This currently only works for hexagonal geometries, and whether a triangular or quadrilateral discretization is used for homogenization depends on the value of [!param](/Mesh/PinMeshGenerator/quad_center_elements). In addition, setting the parameter [!param](/Mesh/PinMeshGenerator/use_as_assembly) to true defines the output pincell structure as a single assembly, ensuring that the block names, outer boundaries, and extra element integers match the conventions used by [`AssemblyMeshGenerator`](AssemblyMeshGenerator.md). This option should be used if defining single assemblies that are to be inputted directly to [`CoreMeshGenerator`](CoreMeshGenerator.md), since [`AssemblyMeshGenerator`](AssemblyMeshGenerator.md) requires the assembly to be composed of multiple pins in a lattice structure.

## Region ID, Block ID, and Block Name Information

The [!param](/Mesh/PinMeshGenerator/region_ids) parameter provides a map of "region_id" values to assign to zones in the pin mesh. Each row in this map corresponds to a single axial layer of the pin and contains individual entries corresponding to the radial zones within the pin, starting from the centermost region and extending radially outward. The number of columns (entries in the row) should be identical to the number of rings + 1 (background region) + number of ducts. The required number of rows is dependent on the number of axial layers in the pin. For 2D pins, a single row of entries should be provided. For 3D pins, multiple rows must be provided (one for each axial layer). For 3D pins, the top row corresponds to the bottom of the pin cell.

The region_ids parameter entries can conveniently be selected to match material ids to be assigned to each region of the problem. Using the same value in multiple entries of the [!param](/Mesh/PinMeshGenerator/region_ids) parameter will effectively assign elements in multiple zones to the same region_id.

Region IDs are mapped to the mesh as an extra element integer, where the integer value for each mesh element will match the information provided in [!param](/Mesh/PinMeshGenerator/region_ids). For ease of use, block ids are generated automatically by the mesh generator, and for users who require element identification by block name, the optional parameter [!param](/Mesh/PinMeshGenerator/block_names) can be defined to set block names in the same manner as [!param](/Mesh/PinMeshGenerator/region_ids). In the resulting mesh, each block name will be prepended with the prefix `RGMB_PIN<pin_type_id>_`, where `<pin_type_id>` is the pin ID provided by the user through [!param](/Mesh/PinMeshGenerator/pin_type). If block names are not provided by the user, block names will be assigned automatically to have the name `RGMB_PIN<pin_type_id>`. If [ReactorMeshParams](ReactorMeshParams.md)/[!param](/Mesh/ReactorMeshParams/region_id_as_block_name) is set to `true`, the resulting element will have the block name `RGMB_PIN<pin_type_id>_REG<region_id>`, where `<region_id>` is the region ID of the element. Note that [!param](/Mesh/ReactorMeshParams/region_id_as_block_name) should not be used in conjunction with [!param](/Mesh/PinMeshGenerator/block_names). Regardless of whether block names are provided or not, the suffix `_TRI` is automatically added to the block name for all triangular elements in the central pin mesh elements when [!param](/Mesh/PinMeshGenerator/quad_center_elements) is set to false. This is to ensure that quadrilateral elements and triangular elements that might otherwise share the same region ID are mapped to separate block names. If [!param](/Mesh/PinMeshGenerator/use_as_assembly) is set to true, the block name will have the prefix `RGMB_ASSEMBLY<pin_type_id>` instead of `RGMB_PIN<pin_type_id>`.

## Reporting ID Information

As mentioned above, the `PinMeshGenerator` object tags the mesh elements with the extra integer reporting ID named "region_id".

The `PinMeshGenerator` object also automatically tags the mesh with the [!param](/Mesh/PinMeshGenerator/pin_type) using the extra integer name "pin_type_id" and, if extruded, the axial layers using the extra integer name "plane_id". If [!param](/Mesh/PinMeshGenerator/use_as_assembly) is set to true, the extra integer name "assembly_type_id" will be generated with integer values equivalent to "pin_type_id".

## Exterior Boundary ID Information

The `PinMeshGenerator` object automatically assigns boundary information derived from the [!param](/Mesh/PinMeshGenerator/pin_type) parameter. The exterior pin boundary is assigned the ID equal to 20000 + the pin type ID and is named "outer_pin_<pin_type_id>" (for example a pin with a pin type ID of 1 will have a boundary ID of 20001 and boundary name of "outer_pin_1"). If [!param](/Mesh/PinMeshGenerator/use_as_assembly) is set to true, the outer boundary name will be "outer_assembly_<pin_type_id>".

If the pin is extruded to three dimensions the top-most boundary ID must be assigned using [!param](/Mesh/ReactorMeshParams/top_boundary_id) and will have the name "top", while the bottom-most boundary must be assigned using [!param](/Mesh/ReactorMeshParams/bottom_boundary_id) and will have the name "bottom".

## Metadata Information

Users may be interested in defining metadata to represent the reactor geometry and region IDs assigned to each geometry zone, which may be useful to users who want mesh geometry and composition information without having to inspect the generated mesh itself. At the pin level, the following metadata is defined on the pin mesh:

- `pin_type`: pin_type id associated with pin mesh, equivalent to the input parameter [!param](/Mesh/PinMeshGenerator/pin_type)
- `pitch`: Pitch of outermost boundary polygon, equivalent to the input parameter [!param](/Mesh/PinMeshGenerator/pitch)
- `is_homogenized`: Whether or not pin mesh is homogenized, equivalent to the input parameter [!param](/Mesh/PinMeshGenerator/homogenized)
- `ring_radii`: Length of ring radii comprising of pin region, equivalent to the input parameter [!param](/Mesh/PinMeshGenerator/ring_radii).
- `duct_halfpitches`: Length of apothems defining the duct locations, equivalent to the input parameter [!param](/Mesh/PinMeshGenerator/duct_halfpitch)
- `ring_region_ids`: 2-D vector of region ids corresponding to radial and axial zones within ring regions of pin mesh, based on the ring-related region ids of the input parameter [!param](/Mesh/PinMeshGenerator/region_ids). Inner indexing is radial zones, while outer index is axial zones.
- `background_region_id`: 1-D vector of region_ids corresponding to axial zones of background regions of pin mesh, based on the background-related region ids of the input parameter [!param](/Mesh/PinMeshGenerator/region_ids).
- `duct_region_ids`: 2-D vector of region ids corresponding to radial and axial zones within duct regions of pin mesh, based on the duct-related region ids of the input parameter [!param](/Mesh/PinMeshGenerator/region_ids). Inner indexing is radial zones, while outer index is axial zones.

In addition, the value of the metadata `reactor_params_name` can be used to retrieve global metadata defined by [ReactorMeshParams](ReactorMeshParams.md). Please refer to [ReactorMeshParams](ReactorMeshParams.md) to see a list of metadata defined by this mesh generator.

For applications where an output mesh does not need to be created and meshing routines can consist entirely of defining reactor-based metadata, the parameter `[Mesh]`/[!param](/Mesh/MeshGeneratorMesh/data_driven_generator) can be set to the mesh generator that would generate an output mesh from RGMB metadata.

## Example Syntax

!listing modules/reactor/test/tests/meshgenerators/pin_mesh_generator/pin_square.i block=Mesh

This is the resulting mesh block layout, where by default a single block is assigned to the triangular elements and another block is assigned to the quadrilateral elements:

!media reactor/meshgenerators/pin_mesh_generator.png
       style=width:40%;
       alt=The mesh layout for a square pin, with a mix of quadrilateral and triangular elements.

This is the resulting "region_id" extra element integer layout, which was chosen by setting the region IDs for each radial region within the pin:

!media reactor/meshgenerators/pin_mesh_generator_rid.png
       style=width:40%;
       alt=Region IDs for the pin mesh.

## Constructive Solid Geometry (CSG)

`PinMeshGenerator` can generate a [constructive solid geometry (CSG)](syntax/CSG/index.md), meaning that `--csg-only` can be called on a mesh input file that contains PinMeshGenerator to represent the pin structure as a CSG object. The generation of the CSG object is controlled by the [`DuctedPinEngUnit`](DuctedPinEngUnit.md) object, which can represent the pin as an [engineering unit](syntax/CSG/index.md#engineering-units) or as expanded CSG surfaces, cells, and universes. Engineering units are expanded by default; setting `expand_units = false` in the [`[ConstructiveSolidGeometry]`](syntax/ConstructiveSolidGeometry/index.md) input block retains them.

The base CSG representation creates a separate cell for each radial and axial region. Radially, a separate CSG surface is created for each entry in [!param](/Mesh/PinMeshGenerator/ring_radii) and [!param](/Mesh/PinMeshGenerator/duct_halfpitch). Each of these radial and axial surfaces are then used to define a separate CSG cell of the geometry. Each of these cells is filled with a material whose material ID is the region ID of that particular radial and axial region of the pincell. Names can be assigned to these material IDs with the [!param](/ConstructiveSolidGeometry/material_ids) and [!param](/ConstructiveSolidGeometry/material_names) parameters of the [`[ConstructiveSolidGeometry]`](syntax/ConstructiveSolidGeometry/index.md#material-names) input block. All CSG cells are added to a single [DuctedPinUnit](DuctedPinEngUnit.md) named `<PIN_NAME>_ducted_pin_unit`, where `<PIN_NAME>` is the name of the `PinMeshGenerator` object. This unit is used as a universe fill in a cell named `<PIN_NAME>_root_cell`, that constrains the pin universe to the outer radial and axial extents of the pin. This cell is the only cell defined in the root universe.  Currently, sector-wise generation of CSG regions are not currently supported by `PinMeshGenerator`.

In the engineering unit representation, the ouput CSG object stores the following attributes that can be retrieved from the [DuctedPinUnit](DuctedPinEngUnit.md) that is defined within `<PIN_NAME>_root_cell`:

- `ring_radii`: the radii of all ring regions in the pin cell, listed in ascending order
- `duct_apothems`: the apothems (center to flat distances) of all duct layers, listed in ascending order
- `fill_mats`: a 2-D vector of the CSG material fills, given by region ID and any assigned name, that fill the radial and axial zones of the pin cell. Inner indexing is radial zones (rings, background, and ducts), while outer index is axial zones
- `geometry_type`: String representing the geometry of the pin cell ("Hex" for hexagonal pins or "Square" for square pins)
- `axial_plane_levels`: List of axial plane levels, for extruded geometries with more than one axial region.

!syntax parameters /Mesh/PinMeshGenerator

!syntax inputs /Mesh/PinMeshGenerator

!syntax children /Mesh/PinMeshGenerator
