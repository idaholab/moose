# ImmersedIGAAction

!syntax description /ImmersedIGA/ImmersedIGAAction

## Overview

`ImmersedIGAAction` builds the `[ImmersedIGA]` block. It creates the finite cell weighting and
installs it in the problem through the quadrature weight interface of the framework, which the XFEM
module also uses; only one of the two can be active in a problem.

- [!param](/ImmersedIGA/ImmersedIGAAction/in_out_test) names the point containment user object
  that tells which side of the surface a point is on.
- [!param](/ImmersedIGA/ImmersedIGAAction/physical_domain) selects the side to solve on, `inside`
  or `outside`.
- [!param](/ImmersedIGA/ImmersedIGAAction/outside_factor) is the weight $\epsilon$ of the other
  side.
- [!param](/ImmersedIGA/ImmersedIGAAction/volume_quadrature) selects the cut cell rule.

The [ImmersedIGA system page](syntax/ImmersedIGA/index.md) describes the rules, their requirements
and the choice of parameters. At setup the action reports an error when finite volume variables
are present, or when AD objects run on a displaced mesh, because neither would see the weights.

## Example input syntax

In this example, the inside of a closed polygon is the physical domain, identified by the user
object `in_out`:

!listing modules/immersed_boundary_method/test/tests/immersed_iga/flower.i block=ImmersedIGA

!syntax parameters /ImmersedIGA/ImmersedIGAAction
