# Thermal Expansion Mismatch in a Coated Coolant Channel

This example computes the steady temperature and stress in a short hexagonal graphite prism with a zirconium carbide (ZrC) coated coolant channel. It couples the [heat transfer](modules/heat_transfer/index.md) and [solid mechanics](modules/solid_mechanics/index.md) modules.

## Problem Description

The graphite is heated uniformly and cooled by convection at the channel wall. Both materials are assumed stress free at 1500 K, which approximates the ZrC deposition temperature reported in [LA-5398-MS](https://doi.org/10.2172/4419566). Because their thermal expansion coefficients differ, cooling from this temperature stresses the bonded layers. The bottom face is a symmetry plane. All other surfaces are insulated, except the cooled channel wall, and traction free. The pinned nodes only remove rigid-body motion.

The materials are linear elastic with constant, representative properties, not design data. The mesh is coarse, so local peak stresses are not converged.

## Example Input File

The mesh is extruded from a two-dimensional hexagon after the channel interior is deleted. Each material has its own [thermal expansion eigenstrain](ComputeThermalExpansionEigenstrain.md).

!listing modules/combined/examples/thermomechanics/coated_channel_thermomechanics.i
