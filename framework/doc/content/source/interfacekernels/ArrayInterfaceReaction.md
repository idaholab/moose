# ArrayInterfaceReaction

## Description

`ArrayInterfaceReaction` is the array-variable counterpart of [InterfaceReaction.md]. It imposes
the first-order reaction

\begin{equation}
R = k_f u - k_b v
\end{equation}

at an interface, where $u$ is the array variable on the primary side and $v$ is given by
[!param](/InterfaceKernels/ArrayInterfaceReaction/neighbor_var) on the secondary side. $v$ is
either a single array variable or several standard variables, whose values are treated as the
components of $v$ in the order they are listed. The number of components of $u$ and $v$ must be
equal. The weak form is $(\psi_i, R)$ for the primary side and $-(\psi_i, R)$ for the secondary
side.

The forward reaction rate coefficient $k_f$ is evaluated on the primary side and the backward
reaction rate coefficient $k_b$ on the secondary side. Each can be a scalar, vector, or matrix
material property. A vector applies a separate coefficient to each component, and a matrix couples
the components.

## Example Input Syntax

!listing test/tests/interfacekernels/1d_interface/array_reaction_1D_steady.i block=InterfaceKernels

!syntax parameters /InterfaceKernels/ArrayInterfaceReaction

!syntax inputs /InterfaceKernels/ArrayInterfaceReaction

!syntax children /InterfaceKernels/ArrayInterfaceReaction
