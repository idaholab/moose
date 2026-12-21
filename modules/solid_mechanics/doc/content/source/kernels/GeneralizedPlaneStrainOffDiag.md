# Generalized Plane Strain Off Diagonal

!syntax description /Kernels/GeneralizedPlaneStrainOffDiag

Kernel `GeneralizedPlaneStrainOffDiag` computes the off-diagonal Jacobian entries to couple the in-plane displacement degree of freedoms with the out-of-plane strain degree of freedom. The out-of-plane direction can be $x$, $y$, or $z$. This object is usually set up by the [GeneralizedPlaneStrainAction](SolidMechanics/GeneralizedPlaneStrain/index.md).

On the displaced mesh, the Jacobian omits the derivative of the deformed area, see
[Generalized Plane Strain](solid_mechanics/generalized_plane_strain.md#jacobian-finite-strain).

!syntax parameters /Kernels/GeneralizedPlaneStrainOffDiag

!syntax inputs /Kernels/GeneralizedPlaneStrainOffDiag

!syntax children /Kernels/GeneralizedPlaneStrainOffDiag
