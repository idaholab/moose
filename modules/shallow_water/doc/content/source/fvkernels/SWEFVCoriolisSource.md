# SWEFVCoriolisSource

!syntax description /FVKernels/SWEFVCoriolisSource

In a frame that rotates with the constant angular velocity $\boldsymbol{\Omega}$
([!param](/FVKernels/SWEFVCoriolisSource/rotation_vector)), the momentum
$\mathbf{q} = h \mathbf{u}$ of the shallow water equations is subject to the Coriolis force
$-2 \boldsymbol{\Omega} \times \mathbf{q}$. Its part normal to the surface is balanced by the
hydrostatic pressure, and for a momentum tangent to a surface with the unit normal $\mathbf{n}$
the tangential part is the source

\begin{equation}
\mathbf{S} = -2 (\boldsymbol{\Omega} \cdot \mathbf{n}) \, \mathbf{n} \times \mathbf{q}.
\end{equation}

The kernel adds the component of $\mathbf{S}$ that belongs to its
[!param](/FVKernels/SWEFVCoriolisSource/variable), so each momentum equation needs its own kernel.
On a surface mesh embedded in three dimensions, where
[!param](/FVKernels/SWEFVCoriolisSource/hw) is given, $\mathbf{n}$ is the normal of the cell and
$2 \boldsymbol{\Omega} \cdot \mathbf{n}$ is the local Coriolis parameter, which varies with
latitude on a sphere. On a planar mesh $\mathbf{n}$ is the $z$-direction, so only the
$z$-component of the rotation vector acts and it equals half the Coriolis parameter of an
$f$-plane.

!syntax parameters /FVKernels/SWEFVCoriolisSource

!syntax inputs /FVKernels/SWEFVCoriolisSource

!syntax children /FVKernels/SWEFVCoriolisSource
