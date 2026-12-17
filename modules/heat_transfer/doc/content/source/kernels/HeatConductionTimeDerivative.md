# HeatConductionTimeDerivative

## Description

`HeatConductionTimeDerivative` implements the time derivative term in the
thermal energy conservation equation. The strong form is

\begin{equation}
\label{eq:hctd}
\underbrace{\rho C_p\frac{\partial T}{\partial t}}_{\textrm{HeatConductionTimeDerivative}} + \text{other kernels} = 0 \in \Omega
\end{equation}

where $\rho$ is density, $C_p$ is the volumetric isobaric specific heat, and $T$ is
temperature.

!alert note
This strong form does *not* assume that $\rho$ or $C_p$ are constant. Eq. [eq:hctd] is the rigorously-derived form which can be used for $\rho$ and $C_p$ which are not constant.

The corresponding weak form using inner-product notation is

\begin{equation}
R_i(u_h) = (\psi_i, \rho c_p\frac{\partial u_h}{\partial t}) \quad \forall \psi_i,
\end{equation}

where $u_h$ is the approximate solution and $\psi_i$ is a finite element test function.

The density and specific heat are specified with material properties,
and the [!param](/Kernels/HeatConductionTimeDerivative/density_name) and
[!param](/Kernels/HeatConductionTimeDerivative/specific_heat) parameters are used to define the material property
name providing those properties.
The Jacobian accounts for partial derivatives of $\rho$ and $C_p$ with respect to the unknown
variable through the material properties named by
[!param](/Kernels/HeatConductionTimeDerivative/density_name_dT) and
[!param](/Kernels/HeatConductionTimeDerivative/specific_heat_dT). The density derivative is
included only if [!param](/Kernels/HeatConductionTimeDerivative/density_name_dT) is provided. If
[!param](/Kernels/HeatConductionTimeDerivative/specific_heat_dT) is not provided, the kernel uses
the property named by [!param](/Kernels/HeatConductionTimeDerivative/specific_heat) with `_dT`
appended, such as `specific_heat_dT` from [HeatConductionMaterial](/HeatConductionMaterial.md),
if a material declares it on every block of the kernel. Otherwise the specific heat derivative is
omitted on all blocks of the kernel; to include it where it is available, use separate kernels for
the blocks with and without the property.
[!param](/Kernels/HeatConductionTimeDerivative/prop_getter_suffix) is appended to the whole
default name, for example `specific_heat_dT_s`. A material with
[!param](/Materials/HeatConductionMaterial/declare_suffix) set to `fuel` declares
`specific_heat_fuel` and `specific_heat_dT_fuel`, so a kernel with
`specific_heat = specific_heat_fuel` needs
[!param](/Kernels/HeatConductionTimeDerivative/specific_heat_dT) set explicitly. The material
computes this derivative with respect to its own temperature variable, which is assumed to be the
kernel variable. If it is not, for instance if the material uses an auxiliary temperature, set
[!param](/Kernels/HeatConductionTimeDerivative/specific_heat_dT) to 0 to omit the derivative. The
Kokkos version of this kernel has no such default.

By default, `HeatConductionTimeDerivative` integrates over the displaced mesh. The Jacobian does
not include derivatives with respect to the displacements. This is exact when the density
conserves mass under deformation, as with `StrainAdjustedDensity` from the solid mechanics module,
because $\rho \, dV$ then does not change with the displacements. With a density that does not
depend on the displacements, the Jacobian misses the change of the volume element.

See also [/HeatCapacityConductionTimeDerivative.md] and [/SpecificHeatConductionTimeDerivative.md].

## Example Input File Syntax

The case below demonstrates the use of `HeatConductionTimeDerivative` where the
density and specific heat are defined by a [HeatConductionMaterial](/HeatConductionMaterial.md) (for specific heat) and a [ParsedMaterial](ParsedMaterial.md) for density.

!listing modules/heat_transfer/test/tests/transient_heat/transient_heat_derivatives.i
  start=Kernels
  end=Executioner
  remove=BCs

!syntax parameters /Kernels/HeatConductionTimeDerivative

!syntax inputs /Kernels/HeatConductionTimeDerivative

!syntax children /Kernels/HeatConductionTimeDerivative
