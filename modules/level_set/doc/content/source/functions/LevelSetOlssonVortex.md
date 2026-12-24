# LevelSetOlssonVortex

!syntax description /Functions/LevelSetOlssonVortex

A common benchmark problem for the level set equation is a two-dimensional vortex velocity field that
fully reverses the advected variable after some time. LevelSetOlssonVortex provides the velocity in
the x and y direction ($v_x$ and $v_y$) defined by [!cite](olsson2005conservative):

\begin{equation}
\begin{aligned}
v_x &= \sin^2(\pi x)\sin(2\pi y) \\
v_y &= -\sin^2(\pi y) \sin(2\pi x)
\end{aligned}
\end{equation}

There are two methods to reverse the velocity direction, "instantaneous" and "cosine". The former
switches the sign of the velocity at the midpoint of the reversal time. The latter applies a cosine
multiplier so that the reversal is smooth.

## Example Input Syntax

!listing modules/level_set/test/tests/functions/olsson_vortex/olsson_vortex.i block=Functions

!syntax parameters /Functions/LevelSetOlssonVortex

!syntax inputs /Functions/LevelSetOlssonVortex

!syntax children /Functions/LevelSetOlssonVortex


!bibtex bibliography
