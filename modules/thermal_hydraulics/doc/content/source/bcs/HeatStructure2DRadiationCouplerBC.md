# HeatStructure2DRadiationCouplerBC

!syntax description /BCs/HeatStructure2DRadiationCouplerBC

The heat flux contribution to the residual $R_i$ for the weak form of the energy equation is computed as:

\begin{equation}
R_i = (\psi_i, \sigma \dfrac{T^4 - T_{coupled}^4}{R}) \quad \forall \psi_i,
\end{equation}

where $\psi_i$ are the test functions, $\sigma$ is the Stefan-Boltzmann constant, $T$ is one heat structure temperature
variable, $T_{coupled}$ the other heat structure temperature variable, and $R$ the radiation resistance.

The radiation resistance is computed as:

!equation
R = \dfrac{1 - \epsilon}{\epsilon} + \dfrac{1}{V} +
    \dfrac{1 - \epsilon_{coupled}}{\epsilon_{coupled}}  \dfrac{A}{A_{coupled}}

where $\epsilon$ is the emissivity of one heat structure boundary, $\epsilon_{coupled}$ the surface emissivity
of the other heat structure's boundary, $V$ the view factor between the two boundaries, $A$ the surface area,
and $A_{coupled}$ the surface area of the coupled heat structure's boundary.

This boundary condition does not include any geometric factor, so it is intended for coordinate systems
that already account for the geometry, such as Cartesian or the native RZ coordinate system. For XY coordinates
interpreted as general cylindrical coordinates, see [HeatStructure2DRadiationCouplerRZBC.md].

!alert note
In THM, most boundary conditions are added automatically by components. This boundary condition is created by
[HeatStructure2DRadiationCouplerRZAC.md] to couple boundaries of two 2D heat structures via radiation.
The boundary condition is added once for each heat structure.

!syntax parameters /BCs/HeatStructure2DRadiationCouplerBC

!syntax inputs /BCs/HeatStructure2DRadiationCouplerBC

!syntax children /BCs/HeatStructure2DRadiationCouplerBC
