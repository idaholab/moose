# ConstructiveSolidGeometry

The `[ConstructiveSolidGeometry]` block generates a [!ac](CSG) model from the mesh generators in the input file and configures the [!ac](JSON) output.
It is the input file equivalent of the `--csg-only` command line option, described in [syntax/CSG/index.md#how-to-generate-a-csg-model].
For a description of [!ac](CSG) in MOOSE and of the contents of the output file, see [syntax/CSG/index.md].

## Example Input Syntax

```
[ConstructiveSolidGeometry]
  output_file = 'my_model_csg.json'
  expand_units = false
[]
```

The presence of the block enables [!ac](CSG)-only mode, so that the mesh generators call `generateCSG()` instead of `generate()` and no finite element mesh is produced.
Setting `generate_csg = false` keeps the block in the input file while running the input normally.

The [!ac](JSON) file is named by `output_file`. By default, it is the name of the input file with `_csg` appended.

All [engineering units](syntax/CSG/index.md#engineering-units) are expanded into standard [!ac](CSG) components before output by default.
Setting `expand_units = false` retains them as engineering units in the output.

## CSG Fill Material Names id=material-names

Mesh generators can fill [!ac](CSG) cells and lattice outer regions with materials given by integer material IDs, such as the region IDs of the reactor module mesh generators.
The `material_ids` and `material_names` parameters assign a name to each listed material ID, for example the name of the material in the material definitions of a downstream Monte Carlo code:

```
[ConstructiveSolidGeometry]
  material_ids = '11 12 13'
  material_names = 'fuel coolant duct'
[]
```

Each named material keeps its ID, and both are written to the [!ac](JSON) output, for example `{"id": 11, "name": "fuel"}`.
A name provided here replaces any name that the mesh generator already gave the material.
Without these parameters, a material given by ID is written with its ID and any name that the mesh generator gave it.
The names are assigned to the [!ac](CSG) objects before engineering units are expanded, so they also apply to the materials of engineering units and to the cells created by expanding them.

A warning lists any material IDs that have neither a name nor an entry in `material_ids`.
Another warning, issued whether or not these parameters are provided, lists any material ID that mesh generators gave more than one name, because the downstream code needs a single name for each ID; listing that ID in `material_ids` assigns it a single name.
Setting `verbose = true` also prints the name assigned to each material ID, marking the IDs that are unused in the geometry and any existing names that were replaced by a different name, and notes any material name that is assigned to more than one material ID.
Several material IDs may share a name, for example to fill regions with different IDs with the same material in the downstream code.

## Command Line Precedence

Command line options take precedence over the block:

- An output file name passed to `--csg-only` overrides `output_file`.
- `--mesh-only`, `--split-mesh`, and `--parse-neml2-only` disable [!ac](CSG)-only mode with a warning.
- When `--csg-only` is used with `generate_csg = false`, [!ac](CSG)-only mode is enabled with a message noting that the command line takes precedence. The `output_file`, `expand_units`, `material_ids`, and `material_names` parameters still apply.

## Input Parameters

!syntax parameters /ConstructiveSolidGeometry/CSGAction heading=None
