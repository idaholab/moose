# SWEFVStageDischargeBC

!syntax description /FVBCs/SWEFVStageDischargeBC

The boundary flux is the numerical flux between the state of the boundary cell (subscript $i$)
and a ghost state (subscript $g$). The ghost state is built from the prescribed free surface
elevation [!param](/FVBCs/SWEFVStageDischargeBC/stage), $\eta = h + b$, and the prescribed
discharge per unit width [!param](/FVBCs/SWEFVStageDischargeBC/discharge), $q$, which is positive
into the domain. At least one of the two is required. Both are functors, so constants, functions
and postprocessors can be used.

With $\vec{n}$ the outward unit normal, $u_n = \vec{u} \cdot \vec{n}$ the normal velocity,
$u_t$ the tangential velocity, and $b_g = b_i$, the ghost state is

- only `stage`: the depth is prescribed and the normal velocity follows from the Riemann invariant
  $u_n + 2\sqrt{gh}$ of the characteristic that leaves the domain,

  \begin{equation}
    h_g = \max(\eta - b_i, 0), \quad
    u_{n,g} = u_{n,i} + 2 \left(\sqrt{g h_i} - \sqrt{g h_g}\right), \quad
    u_{t,g} = u_{t,i};
  \end{equation}

- only `discharge`: the normal momentum is prescribed and the depth is extrapolated,

  \begin{equation}
    h_g = h_i, \quad (h u_n)_g = -q, \quad u_{t,g} = u_{t,i};
  \end{equation}

- both:

  \begin{equation}
    h_g = \max(\eta - b_i, 0), \quad (h u_n)_g = -q, \quad u_{t,g} = 0.
  \end{equation}

Prescribing one quantity is appropriate for subcritical flow, where one characteristic enters the
domain. Prescribe both at a supercritical inflow, and use [SWEFVOutflowBC.md] at a supercritical
outflow. The velocity of a boundary cell shallower than
[!param](/FVBCs/SWEFVStageDischargeBC/dry_depth) is desingularized as in [SWEFVFluxKernel.md].

Like [SWEFVFluxKernel.md], the object is declared once, on the water depth variable, and
assembles the mass and both momentum equations.

!syntax parameters /FVBCs/SWEFVStageDischargeBC

!syntax inputs /FVBCs/SWEFVStageDischargeBC

!syntax children /FVBCs/SWEFVStageDischargeBC
