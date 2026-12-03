# LevelSetOlssonPlane

[!cite](olsson2005conservative) define a level set function ($\Phi$) that differs from the traditional
signed distance function. It ranges from 0 to 1 across a defined thickness ($\epsilon$) and is
commonly called a smeared Heaviside function ($H_{sm}(\Phi)$):

\begin{equation}
H_{sm}(\Phi) =
\begin{cases}
0, & \Phi < -\epsilon, \\
\frac{1}{2} + \frac{\Phi}{2\epsilon} + \frac{1}{2\pi}\sin(\frac{\pi\Phi}{\epsilon}), & -\epsilon \le \Phi \le \epsilon, \\
1, & \Phi > \epsilon.
\end{cases}
\end{equation}

The interface is typically the 0.5 contour, and the boundary layer lies between 0 and 1.

`LevelSetOlssonPlane` creates a plane defined by a point and the normal vector to the plane. The value is
greater than 0.5 on the side of the plane the normal vector points to, and less than 0.5 on the other side.

!listing modules/level_set/test/tests/functions/olsson_plane/olsson_plane.i block=Functions

!syntax parameters /Functions/LevelSetOlssonPlane

!syntax inputs /Functions/LevelSetOlssonPlane

!syntax children /Functions/LevelSetOlssonPlane

!bibtex bibliography
