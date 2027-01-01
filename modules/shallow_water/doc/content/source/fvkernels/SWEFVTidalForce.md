# SWEFVTidalForce

!syntax description /FVKernels/SWEFVTidalForce

The kernel drives ocean tides in the finite volume shallow water equations on a sphere. The mesh
must be the surface of the Earth, centered at the origin, with the Cartesian momentum
$\mathbf{q} = (hu, hv, hw)$ (see [SWEFVFluxKernel.md]).

## Tide-generating acceleration

A body with the gravitational parameter $\mu = G M$ at the geocentric position
$R \hat{\mathbf{R}}$ attracts a point at $\mathbf{r}$ differently than it attracts the center of
the Earth. To leading order in $|\mathbf{r}| / R$ the difference derives from the potential

\begin{equation}
U(\mathbf{r}) = -\frac{\mu}{2 R^3} \left(3 (\hat{\mathbf{R}} \cdot \mathbf{r})^2 - |\mathbf{r}|^2\right)
\end{equation}

and is the tide-generating acceleration

\begin{equation}
\mathbf{a}(\mathbf{r}) = -\nabla U = \frac{\mu}{R^3} \left(3 \hat{\mathbf{R}} (\hat{\mathbf{R}} \cdot \mathbf{r}) - \mathbf{r}\right).
\end{equation}

It points away from the center of the Earth below the body and on the opposite side, and toward
the center on the great circle in between. At the surface of the Earth it reaches
$1.1 \times 10^{-6}\,\mathrm{m/s^2}$ for the Moon and $0.5 \times 10^{-6}\,\mathrm{m/s^2}$ for the
Sun. Its component normal to the surface changes the gravitational acceleration by a relative
amount of $10^{-7}$ and is neglected. The tangential component drives the tides, and the kernel
adds the momentum source

\begin{equation}
\mathbf{S} = \gamma\, h \left(\mathbf{a} - (\mathbf{a} \cdot \mathbf{n}) \mathbf{n}\right), \qquad
\mathbf{a} = \mathbf{a}_\mathrm{Sun} + \mathbf{a}_\mathrm{Moon},
\end{equation}

with the cell normal $\mathbf{n}$, for the momentum component that its
[!param](/FVKernels/SWEFVTidalForce/variable) holds. Each momentum equation needs its own kernel.

The factor $\gamma$, [!param](/FVKernels/SWEFVTidalForce/body_tide_factor), accounts for the tide
of the solid Earth. The tide-generating potential deforms the Earth, which raises the sea bed by
the Love number $h_2$ times the equilibrium tide and adds the potential of the displaced mass,
$k_2$ times the tide-generating potential. The ocean tide relative to the sea bed is therefore
driven by $\gamma = 1 + k_2 - h_2 \approx 0.69$ times the force on a rigid Earth, with
$k_2 \approx 0.30$ and $h_2 \approx 0.61$ for the semidiurnal and diurnal tides. The default
$\gamma = 1$ is a rigid Earth. Self-attraction of the ocean tide and the loading of the sea bed by
it are not included.

## Positions of Sun and Moon

The directions $\hat{\mathbf{R}}$ follow from the absolute time, which is the simulation time
added to [!param](/FVKernels/SWEFVTidalForce/start_datetime) (with
[!param](/FVKernels/SWEFVTidalForce/utc_offset) for a local time) or to
[!param](/FVKernels/SWEFVTidalForce/start_epoch). The simulation time is in seconds unless
[!param](/FVKernels/SWEFVTidalForce/time_unit) names another unit such as `h` or `day`; the
acceleration is converted to that unit, so gravity and the rotation rate must be given in it as
well. The length unit is that of the mesh: the acceleration is linear in the position, and the
gravitational parameters and distances of Sun and Moon stay in SI units. The Sun uses the low-precision formulas of The
Astronomical Almanac and the Moon the leading periodic terms of Meeus, Astronomical Algorithms,
ch. 47; both directions are accurate to about 0.1 degrees. They are rotated into the Earth-fixed
frame with the Greenwich mean sidereal time.

The Earth-fixed frame is the usual Earth-centered, Earth-fixed one: $z$ lies along the rotation
axis toward the north pole, the Greenwich meridian crosses the equator on the $+x$ axis and the
meridian of 90 degrees east on the $+y$ axis. The rotation of the Earth enters the tidal force through this frame; the Coriolis force is
added separately with [SWEFVCoriolisSource.md].

The Moon is kept at its mean distance. The Sun is kept at its mean distance or, with
[!param](/FVKernels/SWEFVTidalForce/sun_distance_model) `= seasonal`, follows the eccentric orbit
of the Earth.

## Example

!listing modules/shallow_water/examples/tidal_force/global_tide.i block=FVKernels GlobalParams

!syntax parameters /FVKernels/SWEFVTidalForce

!syntax inputs /FVKernels/SWEFVTidalForce

!syntax children /FVKernels/SWEFVTidalForce
