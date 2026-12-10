# StackGenerator

!syntax description /Mesh/StackGenerator

## Overview

The `StackGenerator` object allows to create a new 2D or 3D mesh by stitching
several 2D or 3D meshes on top of each other (and so create a stack).

The parameters to be provided are the input meshes, the dimension of the meshes
(you can only stack together meshes of the same dimension), the names of the
boundaries to be stitched, and the vertical height of the bottom of the final mesh.

The sidesets where consecutive inputs are stitched together are discarded by default.
They can be kept as boundaries with [!param](/Mesh/StackGenerator/interface_boundaries), which takes one name for each
pair of consecutive inputs. The boundaries at the two ends of the stack can be renamed with
[!param](/Mesh/StackGenerator/new_top_boundary) and [!param](/Mesh/StackGenerator/new_bottom_boundary).

## Further StackGenerator Documentation

!syntax parameters /Mesh/StackGenerator

!syntax inputs /Mesh/StackGenerator

!syntax children /Mesh/StackGenerator
