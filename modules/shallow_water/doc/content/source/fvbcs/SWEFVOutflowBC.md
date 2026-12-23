# SWEFVOutflowBC

!syntax description /FVBCs/SWEFVOutflowBC

The boundary flux is the numerical flux between the state of the boundary cell,
$(h_i, (h\vec{u})_i, b_i)$, and a ghost state that extrapolates it with zero gradient,

\begin{equation}
  h_g = h_i, \quad (h\vec{u})_g = (h\vec{u})_i, \quad b_g = b_i.
\end{equation}

The Riemann solver then returns the physical flux of the boundary cell, which lets waves leave
the domain. Supercritical outflow is transmitted exactly. For subcritical flow no information
enters through the boundary, so use [SWEFVStageDischargeBC.md] where a downstream stage or
discharge controls the flow.

Like [SWEFVFluxKernel.md], the object is declared once, on the water depth variable, and
assembles the mass and both momentum equations.

!syntax parameters /FVBCs/SWEFVOutflowBC

!syntax inputs /FVBCs/SWEFVOutflowBC

!syntax children /FVBCs/SWEFVOutflowBC
