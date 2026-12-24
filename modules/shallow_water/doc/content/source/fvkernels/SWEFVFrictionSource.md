# SWEFVFrictionSource

!syntax description /FVKernels/SWEFVFrictionSource

The kernel adds Manning bed friction to a momentum equation of the finite volume discretization
of the shallow water equations. With the momentum $\mathbf{q} = (hu, hv)$, the source of the
momentum component $q_i$ is

\begin{equation}
S_i = -\frac{g n^2 |\mathbf{q}| q_i}{h^{7/3}},
\end{equation}

where $h$ is the water depth, $g$ the gravitational acceleration and $n$ the Manning roughness
coefficient. This is the friction slope $n^2 |\mathbf{u}| u_i / h^{4/3}$ multiplied by $g h$ and
written in the conserved variables.

The component is selected by the [!param](/FVKernels/SWEFVFrictionSource/variable), so the two
momentum equations each need their own kernel. On a surface mesh embedded in three dimensions the
momentum has the third component [!param](/FVKernels/SWEFVFrictionSource/hw). The velocity is
desingularized below the depth [!param](/FVKernels/SWEFVFrictionSource/dry_depth) as in
[SWEFVFluxKernel.md], so the friction vanishes continuously with the depth.
[!param](/FVKernels/SWEFVFrictionSource/manning_coefficient) and
[!param](/FVKernels/SWEFVFrictionSource/gravity) are functors and may vary in space and time.

The source is stiff in shallow water because of the factor $h^{-7/3}$, which favors an implicit
time integration of this term. With explicit time integration, a forward Euler step multiplies
the momentum by $1 - r \Delta t$ with the decay rate $r = g n^2 |\mathbf{q}| / h^{7/3}$, which is
unstable for $r \Delta t > 2$. Setting
[!param](/FVKernels/SWEFVFrictionSource/limit_to_time_step) replaces $r$ by
$\min(r, 1 / \Delta t)$, so that friction at most brings the flow to rest within one step.

!syntax parameters /FVKernels/SWEFVFrictionSource

!syntax inputs /FVKernels/SWEFVFrictionSource

!syntax children /FVKernels/SWEFVFrictionSource
