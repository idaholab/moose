# LevelSetSlottedDisk

This function computes the signed distance of the slotted disk of Zalesak's rotation test, positive
inside the disk. The disk has radius $R$ about `center` $(c_x, c_y)$. Its slot has width $w$
(`slot_width`), opens toward $-y$ and reaches `slot_depth` $=D$ up from the disk's bottom edge. The
value is

\begin{equation}
  d(x, y) = \min\left(R - r,\; b\right),
\end{equation}
where $r$ is the distance to the center and $b$ is the signed distance to the slot's rectangle,
positive outside it. The rectangle spans $x \in c_x \pm w/2$ and $y \in [c_y - R - w,\, c_y - R + D]$,
so it reaches $w$ below the disk and cuts it cleanly. With $y_m = c_y - R + (D - w)/2$,
$q_x = |x - c_x| - w/2$ and $q_y = |y - y_m| - (D + w)/2$,

\begin{equation}
  b = \sqrt{\max(q_x, 0)^2 + \max(q_y, 0)^2} + \min(\max(q_x, q_y), 0).
\end{equation}

The zero contour is exact. The value is a signed distance except near the slot's corners, where the
minimum of two distances is only a bound. [!cite](quezada2019monolithic) use it as the initial
condition of Zalesak's disk.

## Example Syntax

!listing modules/level_set/test/tests/functions/slotted_disk/slotted_disk.i block=Functions

!syntax parameters /Functions/LevelSetSlottedDisk

!syntax inputs /Functions/LevelSetSlottedDisk

!syntax children /Functions/LevelSetSlottedDisk

!bibtex bibliography
