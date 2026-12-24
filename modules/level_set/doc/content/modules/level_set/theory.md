# Level Set Module Theory

## Introduction

The level set method tracks a moving front [!cite](osher2006level). The front is a contour of a
variable $u$ that is carried by a known velocity $\vec{v}$, which is the advection equation

\begin{equation}
  \label{eqn:pure_advection}
  \frac{\partial u}{\partial t} + \vec{v}\cdot\nabla u = 0,
\end{equation}
where $t$ is time. Traditionally $u$ is the signed distance from the front. The Galerkin finite
element method needs stabilization to avoid node-to-node oscillations, and $u$ loses its shape as it
is carried, so it must be restored, or "re-initialized", from time to time. The module provides three
methods, which the [examples](level_set/level_set_examples.md) compare:

- the level set equation alone ([Weak Form](#weak-form)), optionally with SUPG stabilization
  ([Stabilization](#stabilization));
- the conservative level set method, with a re-initialization after each time step
  ([Reinitialization](#reinitialization));
- the monolithic conservative level set method, which keeps $u$ a signed distance within a single
  solve ([Monolithic Conservative Level Set](#monolithic-conservative-level-set)).

## Weak Form

The weak form of [eqn:pure_advection] is: find $u_h$ such that

\begin{equation}
  \label{eqn:pure_advection_weak}
  \left(\frac{\partial u_h}{\partial t}, \psi_i\right) + (\vec{v} \cdot \nabla u_h, \psi_i) = 0
\end{equation}
holds for every admissible test function $\psi_i$. Here $u_h$ is the finite element approximation of
$u$ and $(u, v) \equiv \int_{\Omega} uv \;\text{d}x$. The second term is the
[LevelSetAdvection](/LevelSetAdvection.md) kernel, which takes the velocity as a coupled variable.

## Stabilization

The Galerkin method for a pure advection equation oscillates from node to node. The module includes
the Streamline Upwind/Petrov-Galerkin (SUPG) method [!cite](brooks1982streamline,donea2003finite),
which for [eqn:pure_advection_weak] is

\begin{equation}
  \label{eqn:supg}
  \left(\frac{\partial u_h}{\partial t} + \vec{v}\cdot\nabla u_h, \psi_i + \frac{h}{2\|\vec{v}\|}(\vec{v} \cdot \nabla\psi_i)\right) = 0,
\end{equation}
where $h$ is the element length and $\|\vec{v}\|$ is the Euclidean norm of the velocity. The
$h$-dependent terms add the artificial diffusion

\begin{equation}
  \left(\frac{h}{2\|\vec{v}\|} \vec{v}\cdot\nabla u_h, \vec{v} \cdot \nabla\psi_i \right)
\end{equation}
along the streamlines. The method is consistent, since the residual of [eqn:pure_advection] is the
first argument of the inner product. The added terms are the [LevelSetTimeDerivativeSUPG](/LevelSetTimeDerivativeSUPG.md) and
[LevelSetAdvectionSUPG](/LevelSetAdvectionSUPG.md) kernels.

## Reinitialization

The conservative level set method of [!cite](olsson2005conservative) conserves the area or volume
inside the front. Its $u$ is a smoothed step, from 0 to 1 across the front over a width set by
$\epsilon$, and the front is its 0.5 contour. After each time step a re-initialization restores the
width of the step without moving the front.

The weak form of the re-initialization is: find $U_h$ such that

\begin{equation}
  \label{eqn:reinit_weak}
  \left(\frac{\partial U_h}{\partial \tau}, \psi_i\right) + \left(\nabla\psi_i, -f\hat{n}_{\ast} + \epsilon\nabla U_h\right) = 0
\end{equation}
holds for every admissible $\psi_i$, where $\tau$ is a pseudo time, $\hat{n}_{\ast}$ is the normal
computed from $u_h$ at $\tau = 0$, $f \equiv U_h(1-U_h)$, and $U_h(\tau=0) = u_h$. The first term
compresses the step along the normal and the second diffuses it. The modified formulation of
[!cite](olsson2007conservative) diffuses along the normal only, with $\epsilon(\nabla U_h \cdot
\hat{n}_{\ast})\hat{n}_{\ast}$ in place of $\epsilon\nabla U_h$, so that the front does not move
along itself. Both are the [LevelSetOlssonReinitialization](/LevelSetOlssonReinitialization.md)
kernel, which can take a continuous normal from [LevelSetNodalNormal](/LevelSetNodalNormal.md).

The re-initialization is a sub-application ([LevelSetReinitializationMultiApp](/LevelSetReinitializationMultiApp.md))
that is solved after each time step. It runs either to steady state, detected when

\begin{equation}
  \label{eqn:steady_state}
  \frac{\|U_h^{m+1} - U_h^{m}\|}{\Delta\tau} < \delta,
\end{equation}
where $\delta$ is a problem-dependent tolerance and $U_h^m \equiv U_h(\tau=m\Delta \tau)$
([LevelSetOlssonTerminator](/LevelSetOlssonTerminator.md)), or for a fixed number of pseudo time
steps. Then $u_h$ is set to $U_h$ and the next time step begins.

## Monolithic Conservative Level Set

The monolithic method of [!cite](quezada2019monolithic) needs no second solve. Its unknown $u_h$ is a
signed distance, positive inside the front, and it conserves the integral of the smoothed sign

\begin{equation}
  S_\epsilon(u) = \begin{cases} -1, & u \le -\epsilon, \\ u/\epsilon + \sin(\pi u/\epsilon)/\pi, & |u| < \epsilon, \\ 1, & u \ge \epsilon. \end{cases}
\end{equation}
The weak form is: find $u_h$ such that

\begin{equation}
  \left(\frac{S_\epsilon(u_h) - S_\epsilon(u_h^{old})}{\Delta t}, \psi_i\right) - \left(S_\epsilon(u_h)\,\vec{v}, \nabla\psi_i\right) + \left(\nabla\psi_i, \lambda(\nabla u_h - \vec{q})\right) = 0
\end{equation}
holds for every admissible $\psi_i$. The three terms are the
[LevelSetSignTimeDerivative](/LevelSetSignTimeDerivative.md),
[LevelSetSignAdvection](/LevelSetSignAdvection.md) and
[LevelSetDistancePenalty](/LevelSetDistancePenalty.md) kernels. The first two conserve
$\int_\Omega S_\epsilon(u_h)\,d\Omega$ exactly. The third keeps $|\nabla u_h|$ near 1: $\vec{q}$ is a
continuous approximation of the normal $\nabla u_h/|\nabla u_h|$
([LevelSetNodalNormal](/LevelSetNodalNormal.md)), and $\lambda$ is a velocity set from the mesh size
$h$, a velocity scale $U$ and the initial distance $d_0$, with mean $\bar{d}_0$, as
$\lambda = hU/\max|d_0 - \bar{d}_0|$.
Where the flow crosses the boundary, [LevelSetSignAdvectionBC](/LevelSetSignAdvectionBC.md) adds the
boundary flux. The advection takes the velocity as a functor at its quadrature points; the examples
give it the exact velocity through a functor material, and a velocity variable only for the CFL time
step.

The time scheme is implicit Euler or Crank-Nicolson. The penalty is evaluated at the new time
under both,
because outside the band $|u_h| < \epsilon$, where $S'_\epsilon = 0$, the average of Crank-Nicolson
does not damp its error. The normal $\vec{q}$ is that of the middle of the step, found with
fixed-point iterations ([LevelSetDistancePenalty](/LevelSetDistancePenalty.md)).

## Adaptivity

A [ValueRangeMarker](/ValueRangeMarker.md) can refine the mesh near the front, where $u_h$ is between
two values, and [LevelSetMeshRefinementTransfer](/LevelSetMeshRefinementTransfer.md) gives the
re-initialization the same mesh.

!bibtex bibliography
