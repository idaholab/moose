# Ducted Pin Engineering Unit

`DuctedPinEngUnit` is a built-in [engineering unit](source/csg/CSGEngUnit.md) that represents a 2-D/infinite or 3-D cylindrical pin structure surrounded by hexagonal or square ducts.
It defines this structure by specifying the apothems (center-to-flat distances) of the ducts, the ring radii, the fill materials of each radial and axial pin region, and the geometry type ("Hex" or "Square") of the pin cell. When expanded, the [CSG](syntax/CSG/index.md)-based representation returns a universe that represents the ducted pin. This is an infinite universe both radially and axially, with surfaces defined at each radial cylinder, radial duct, and axial boundary, and cells that define each region within the pin.
General information on how engineering units are created, used, and expanded within a `CSGBase` instance can be found in [source/csg/CSGBase.md#engineering-units].

## Construction

A `DuctedPinEngUnit` is created like any other engineering unit by constructing a unique pointer and adding it to the `CSGBase` instance with `addEngUnit()` (see [source/csg/CSGBase.md#engineering-units]).
The constructor requires a unique name, the geometry type ("Hex" or "Square"), the ring radii, the duct apothems, the fill materials, the list of axial plane levels for 3-D pins, and a list of axial plane names for 3-D pins. For pin cell structures with no axial variation, an empty list should be passed into the final two parameters. The fill materials are `CSGMaterial` objects provided as a 2-D list, where the inner index represents the radial regions (starting from the innermost radial ring and expanding radially outwards to the outermost ducted region), and the outer index represent the axial regions (starting from the bottom-most axial layer and incrementing axially upward). [PinMeshGenerator.md] gives each material the region ID of its region as the material ID. The unit returns its fill materials from `getMaterials()`, so that names assigned with [`[ConstructiveSolidGeometry]`](syntax/ConstructiveSolidGeometry/index.md#material-names) apply to them (see [source/csg/CSGEngUnit.md#unit-materials]).

The duct apothems and ring radii should be provided in ascending order. For a pin with `R` rings and `D` ducts, `R` + `D` + 1 fill materials should be provided radially, where the final material is used to fill the region outside of the outermost radial boundary.  Axially, the plane levels should also be provided in ascending order. For a pin with `A` axial levels, `A` + 1 lists of fill materials should be provided axially, where the first axial region represents the negative halspace of the bottom-most axial level, and the last axial region represents the positive halfspace of the top-most axial level. The axial plane names provided to the `DuctedPinEngUnit` constructor are used to set the names of the CSGPlane objects representing each axial plane in the ducted pin.

!listing reactor/src/meshgenerators/PinMeshGenerator.C start=Define pin engineering unit and add it to CSGBase end=addEngUnit include-end=true

## Attributes

The `getAttributes()` method returns a map containing the parameters of the ducted pin cell:

| Attribute            | Type                                    | Description                                                        |
|----------------------|-----------------------------------------|--------------------------------------------------------------------|
| `duct_apothems`      | `std::vector<Real>`                     | List of duct apothems of ducted pin cell                           |
| `ring_radii`         | `std::vector<Real>`                     | List of ring radii of ducted pin cell                              |
| `fill_mats`          | `std::vector<std::vector<CSGMaterial>>` | Radial (inner indexing) and axial (outer indexing) fill materials |
| `geometry_type`      | `std::string`                           | Geometry type ("Hex" or "Square") of pin cell                      |
| `axial_plane_levels` | `std::vector<Real>`                     | List of axial plane levels for 3-D pin cell                        |

Note: `axial_plane_levels` will exist in the map only if axial geometry information was provided to the `DuctedPinEngUnit` constructor.

## Expansion

When a `DuctedPinEngUnit` is expanded (see [source/csg/CSGBase.md#expansion]), its `expandUnit()` implementation creates a single infinite universe. This universe contains the concentric hexagonal/square cells that represent the hexagonal/square ducts for each axial region. The inner-most duct cell is filled by a [PinUniverseEngUnit](PinUniverseEngUnit.md) to represent the concentric cylindrical rings of the pin, while the rest of the duct cells contains the fill material of that region. Each of the concentric hexgonal/square ducts is defined using [CSGNPolygonUnit](CSGNPolygonUnit.md).
