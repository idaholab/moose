# ExplicitSSPRungeKutta

## Introduction

This time integrator includes explicit Strong Stability Preserving (SSP)
Runge-Kutta time integration methods, of orders 1, 2, and 3, deriving from
[/ExplicitTimeIntegrator.md], meaning that no nonlinear solver is invoked. The
key feature of SSP Runge-Kutta methods is that they preserve the strong
stability properties (in any norm or seminorm) of the explicit/forward Euler
method [!cite](gottlieb2005).

## Formulation

For the ODE
\begin{equation}
  \frac{d u}{d t} = f(u(t), t) \,,
\end{equation}
the SSP Runge-Kutta methods up to order 3 can be expressed in the following form
for a time step:
\begin{equation}
  u^{(0)} = u^n \,,
\end{equation}
\begin{equation}
  u^{(s)} = \sum\limits_{k=0}^{s-1} a_{s,k} u^{(k)} + b_s \Delta t f\left(u^{(s-1)}, t^n + c_s\Delta t\right) \,,
    \qquad i = 1,\ldots,N_s \,,
\end{equation}
\begin{equation}
  u^{n+1} = u^{(N_s)} \,,
\end{equation}
where $N_s$ is the number of stages and for methods up to order 3, is also the
order of accuracy. The coefficients $a_{i,j}$, $b_i$, and $c_i$ can be
conveniently expressed in the following tabular form:
\begin{equation}
  \begin{array}{c|c}
    \mathbf{c} & \mathbf{A}\\\hline
    & \mathbf{b}^T\\
  \end{array} \,.
\end{equation}
Respectively, the tables for the methods of orders 1, 2, and 3 are as follows:
\begin{equation}
  \begin{array}{c|c}
    0 & 1\\\hline
    & 1\\
  \end{array} \,,
\end{equation}
\begin{equation}
  \begin{array}{c|c c}
    0 & 1           & \\
    1 & \frac{1}{2} & \frac{1}{2}\\\hline
      & 1           & \frac{1}{2}\\
  \end{array} \,,
\end{equation}
\begin{equation}
  \begin{array}{c|c c}
    0           & 1           &             &\\
    1           & \frac{3}{4} & \frac{1}{4} &\\
    \frac{1}{2} & \frac{1}{3} & 0           & \frac{2}{3}\\\hline
                & 1           & \frac{1}{4} & \frac{2}{3}\\
  \end{array} \,.
\end{equation}
These methods have the following time step size requirement for stability:
\begin{equation}
  \Delta t < \gamma \Delta t_{FE} \,, \quad \gamma = \min\limits_{i,k} \frac{a_{i,k}}{b_i} \,.
\end{equation}
where $\Delta t_{FE}$ is the maximum time step size for stability of the forward
Euler method. For these methods of order 1, 2, 3, $\gamma = 1$.

In MOOSE, generally the system of ODEs to be solved result from discretization
using the finite element method, and thus a mass matrix exists:
\begin{equation}
  \mathbf{M}\frac{d \mathbf{u}}{d t} = \mathbf{f}\left(\mathbf{u}(t), t\right) \,.
\end{equation}
In this case, the stage $s$ solution is actually the following:
\begin{equation}
  \mathbf{u}^{(s)} = \sum\limits_{k=0}^{s-1} a_{s,k} \mathbf{u}^{(k)}
    + \mathbf{M}^{-1} b_s \Delta t \mathbf{f}\left(\mathbf{u}^{(s-1)}, t^n + c_s\Delta t\right) \,.
\end{equation}
As an implementation note, the usual mass matrix entry is
\begin{equation}
  m_{i,j} = (\phi_i, \phi_j) \,.
\end{equation}
However, in MOOSE, the mass matrix includes the time step size:
\begin{equation}
  m_{i,j} = \frac{(\phi_i, \phi_j)}{b_i \Delta t} \,,
\end{equation}
\begin{equation}\label{eq:ssprk_no_bc}
  \mathbf{u}^{(s)} = \sum\limits_{k=0}^{s-1} a_{s,k} \mathbf{u}^{(k)}
    + \mathbf{M}^{-1} \mathbf{f}\left(\mathbf{u}^{(s-1)}, t^n + c_s\Delta t\right) \,.
\end{equation}

## Dirichlet Boundary Conditions Treatment

Now consider the case where one or more degrees of freedom are subject to strong
(Dirichlet) boundary conditions:
\begin{equation}
  u_i(t) = g(\mathbf{x}_i, t) \,, \qquad i \in \mathcal{I}_\text{Dirichlet} \,.
\end{equation}
MOOSE computes each stage as one Newton step on the stage residual
\begin{equation}\label{eq:ssprk_stage_residual}
  \mathbf{r}\left(\mathbf{u}^{(s)}\right) = \mathbf{M}\left(\mathbf{u}^{(s)}
    - \sum\limits_{k=0}^{s-1} a_{s,k} \mathbf{u}^{(k)}\right)
    - \mathbf{f}\left(\mathbf{u}^{(s-1)}, t^n + c_s\Delta t\right) \,.
\end{equation}
This residual is linear in $\mathbf{u}^{(s)}$, so one Newton step from any initial
guess $\mathbf{u}^{(s)}_0$ gives the stage solution of [eq:ssprk_no_bc]:
\begin{equation}\label{eq:ssprk_stage_update}
  \mathbf{M}\mathbf{\delta u}^{(s)} = -\mathbf{r}\left(\mathbf{u}^{(s)}_0\right) \,,
  \qquad
  \mathbf{u}^{(s)} = \mathbf{u}^{(s)}_0 + \mathbf{\delta u}^{(s)} \,.
\end{equation}
The initial guess is $\mathbf{u}^{(s-1)}$ with the libMesh (example
[FunctionLibmeshDirichletBC](FunctionLibmeshDirichletBC.md)) or MOOSE preset (example
[FunctionDirichletBC](FunctionDirichletBC.md)) Dirichlet values of the current stage time imposed,
equivalent to what is done for the initial guess for MOOSE/libMesh's traditional implicit nonlinear
solver machinery. To be clear, the time of the solution that stage $s$ computes and that is used for
the Dirichlet condition evaluation is:
\begin{equation}
  t^{(s)} = \left\{\begin{array}{l l}
    t^n + c_{s+1}\Delta t \,, & \text{for an intermediate stage}\\
    t^{n+1} \,,              & \text{for the last stage}
    \end{array}\right. \,.
\end{equation}
The only place that the initial guess, $u_0^{(s)}$, is used is in evaluation of the time derivative
of the current stage. Otherwise the residual and Jacobian are evaluated using $\mathbf{u}^{(s-1)}$.

When $\Delta t$ is refined with the mesh at a fixed fraction of the stability limit, imposition of
boundary values of the intermediate stages using the method described above can reduce the order
of accuracy. For the 3rd-order method, [!cite](zhao2019) gives boundary values that avoid this:
\begin{equation}
  u_i^{(1)} = g(\mathbf{x}_i, t^n) + \Delta t g'(\mathbf{x}_i, t^n) \,,
\end{equation}
\begin{equation}
  u_i^{(2)} = g(\mathbf{x}_i, t^n) + \frac{1}{2}\Delta t g'(\mathbf{x}_i, t^n)
    + \frac{1}{4} \Delta t^2 g''(\mathbf{x}_i, t^n) \,,
\end{equation}
\begin{equation}
  u_i^{(3)} = g(\mathbf{x}_i, t^{n+1}) \,.
\end{equation}

[ssprk_convergence_with_bc] shows the convergence rates for an MMS problem with
time-dependent Dirichlet boundary conditions, and [ssprk_convergence_no_bc]
shows them for an MMS problem without time-dependent Dirichlet boundary
conditions. Each method converges at its formal order in both problems. Both studies refine
$\Delta t$ on a fixed mesh, so $\Delta t$ moves away from the stability limit, which is
why the boundary condition modification proposed by [!cite](zhao2019) is unnecessary
in this case.

!media media/time_integrators/ssprk_convergence_with_bc.png
       id=ssprk_convergence_with_bc
       caption=Convergence rates for SSPRK methods on an MMS problem with
         time-dependent Dirichlet boundary conditions
       style=width:100%;padding:20px;

!media media/time_integrators/ssprk_convergence_no_bc.png
       id=ssprk_convergence_no_bc
       caption=Convergence rates for SSPRK methods on an MMS problem without
         time-dependent Dirichlet boundary conditions
       style=width:100%;padding:20px;

## Implementation

[eq:ssprk_stage_update] is implemented as described in the following sections:

### `computeTimeDerivatives()`

The time derivative of stage $s$ uses the current solution $\mathbf{u}$ of the
libMesh system:
\begin{equation}
  \dot{\mathbf{u}} = \frac{\mathbf{u}
    - \sum\limits_{k=0}^{s-1} a_{s,k} \mathbf{u}^{(k)}}{b_s \Delta t} \,.
\end{equation}
Its Jacobian `_du_dot_du` is $1/(b_s \Delta t)$. The "current solution" is the
initial guess, $u_0^{(0)}$ described above.

### `solveStage()`

- `NonlinearSystemBase::setInitialSolution()` makes the solution the initial guess
  at $t^{(s)}$.
- `computeJacobianTag()` computes the "time" Jacobian using the previous stage solution and time
  $\mathbf{u}^{(s-1)}$ and $t^n + c_s\Delta t$ respectively. In practice the Jacobian is the
  traditional finite element mass matrix, which is a constant, divided by $b_s\Delta t$ (the time
  derivative coefficient, `_du_dot_du` shown immediately above), such that the result is a function
  only of the time step *difference* and does not depend on the solution nor time step *value*. An
  exception would be if the finite element mass matrix involves multiplication by a
  solution-dependent density, in which case that density would be evaluated at the previous stage
  solution state. Dirichlet constraint rows are zeroed except for a one on the diagonal.
- `computeExplicitResidual()` computes the "time" residual and $\mathbf{f}$ in one
  element loop, again at $\mathbf{u}^{(s-1)}$ and $t^n + c_s\Delta t$, and adds them.
  The nodal boundary conditions then replace their rows; *these* objects use $u_0^{s}$ and
  $t^{(s)}$.
- The linear solve gives $\mathbf{\delta u}^{(s)}$. MOOSE adds it to the initial
  guess and enforces the DofMap constraints, yielding the final solution $u^{(s)}$.

### `postResidual()`

Here the time residual is added to the non-time residual.

!syntax parameters /Executioner/TimeIntegrator/ExplicitSSPRungeKutta

!syntax inputs /Executioner/TimeIntegrator/ExplicitSSPRungeKutta

!syntax children /Executioner/TimeIntegrator/ExplicitSSPRungeKutta

!bibtex bibliography
