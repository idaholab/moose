# SWELongitudeLatitudeFunction

!syntax description /Functions/SWELongitudeLatitudeFunction

Geographic data such as bathymetry is tabulated in longitude and latitude, while a spherical
shallow water mesh has Cartesian coordinates. This function converts a point $(x, y, z)$ in the
Earth-centered Earth-fixed frame ($+x$ through the Greenwich meridian on the equator, $+y$ through
$90^\circ$ east, $+z$ through the north pole, the frame used by
[SWEFVTidalForce](SWEFVTidalForce.md)) to

\begin{equation}
  \lambda = \operatorname{atan2}(y, x), \qquad \varphi = \operatorname{atan2}\left(z, \sqrt{x^2 + y^2}\right),
\end{equation}

and returns the value of [!param](/Functions/SWELongitudeLatitudeFunction/function) at
$(\lambda, \varphi, 0)$, with both angles in degrees. The radius of the point does not enter, so
points on the flat faces of a surface mesh are projected radially.

Data on a regular longitude-latitude grid can be supplied as a table with
[PiecewiseBilinear](PiecewiseBilinear.md) using `xaxis = 0` and `yaxis = 1`, or as an image with
[ImageFunction](ImageFunction.md) using `origin = '-180 -90 0'` and `dimensions = '360 180 0'`.
The data must cover longitudes from $-180^\circ$ to $180^\circ$ and latitudes from $-90^\circ$
to $90^\circ$. The ocean tide example reads the bed elevation from a 16 bit grayscale image:

!listing modules/shallow_water/examples/ocean_tide/ocean_tide_base.i block=Functions

!syntax parameters /Functions/SWELongitudeLatitudeFunction

!syntax inputs /Functions/SWELongitudeLatitudeFunction

!syntax children /Functions/SWELongitudeLatitudeFunction
