# ADMHDFormLossFunctorMaterial

## Overview

This [functor material](/FunctorMaterials/index.md) computes a minor/form loss coefficient for the [ADIncompressibleMomentumSPScalarKernel.md] or [ADCoupledPressureIncompressibleMomentumSPScalarKernel.md] arising from Magnetohydrodynamic (MHD) effects using [!eqref](modules/thermal_hydraulics/theory_manual/path_integrated_incompressible_model/index.md#mhd_loss). The property is named by the `K_name` parameter or, if that is omitted, after the object itself, and is consumed through the `forms_losses` parameter of the momentum kernels.

The coefficient is formed from the segment's mass flux magnitude, $G = (|\dot{m}| / A)(\rho / \rho_{\text{ref}})$, where $\rho_{\text{ref}}$ is the density of the optional [!param](/FunctorMaterials/ADMHDFormLossFunctorMaterial/reference_fp) liquid, and $\rho_{\text{ref}} = \rho$ otherwise. $G$ is bounded below by $10^{-3}$ so that the coefficient remains finite at zero flow. Fluid properties are evaluated at the mean of the segment fluid temperature $T_f$ and its upwinded inlet value, taken from the nominal inlet or outlet neighbor according to the sign of $\dot{m}$.

The configuration factor $f_{config}$ and the wall-term offset $\delta$ of [!eqref](modules/thermal_hydraulics/theory_manual/path_integrated_incompressible_model/index.md#mhd_loss) are fixed at $f_{config} = 1$ and $\delta = 0$, which assumes a circular duct and a uniform magnetic field perpendicular to the flow. They are not input parameters, so other duct geometries and field orientations are not supported.

## Evaluation

Like any functor material property, the coefficient is defined only on the blocks of this material, and consumers must evaluate it with a spatial argument located on one of those blocks. The remaining functor parameters are evaluated at that same spatial argument and state. The coupled mass flow rate and fluid temperatures are `SCALAR` variables, so they do not vary in space.

## Example Input File Syntax

!listing modules/thermal_hydraulics/test/tests/scalarkernels/PathIntegratedIncompressibleVerification/mhd_loss_coeff.i block=FunctorMaterials

!syntax parameters /FunctorMaterials/ADMHDFormLossFunctorMaterial

!syntax inputs /FunctorMaterials/ADMHDFormLossFunctorMaterial

!syntax children /FunctorMaterials/ADMHDFormLossFunctorMaterial
