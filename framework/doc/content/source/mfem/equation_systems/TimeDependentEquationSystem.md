# TimeDependentEquationSystem

!if! function=hasCapability('mfem')

For transient problems, time derivatives $\dot{u}$ of the trial variables $u$ will also be
present in the weak form.

!equation
\left(\mathcal{T}(\dot{u}), v\right)_{\Omega} + {\left(\mathcal{L}(u), v\right)_{\Omega}
=\left(f,v\right)_{\Omega}\,\,\,\forall v \in V}

Contributions to $\left(\mathcal{T}(\phi_j), \varphi_i\right)_{\Omega}$ are given by
time derivative kernels such as
 [MFEMTimeDerivativeMassKernel.md].

Currently, transient problems in MOOSE's wrapping of MFEM are solved using an implicit backwards
Euler method.
Denoting $u_n=u(t+\delta t)$, $u_{n-1}=u(t)$ and approximating
$u(t+\delta t) \approx u(t) + \delta t \dot{u}(t+\delta t)$, we have

!equation
\left([\mathcal{T}+\delta t\mathcal{L}](u_n), v\right)_{\Omega}
=\left([\delta t f + \mathcal{T}(u_{n-1})],v\right)_{\Omega}\,\,\,\forall v \in V

The equations of [MFEMGlobalScalarVariable.md] objects, and their couplings to field variables, are
treated in the same way. Contributions to the blocks $B$, $C$, $D$ and $\vec{g}$ described in
[EquationSystem.md] that do not involve time derivatives are multiplied by $\delta t$. Those
involving the time derivative $\dot{s}$ of a global scalar variable, or the time derivative
$\dot{u}$ of a field variable coupled to a global scalar variable, are not. They are added to the
same blocks of the matrix, multiplying $s_n$ or $u_n$, and to the right hand side, multiplying
$s_{n-1}$ or $u_{n-1}$.

!if-end!

!else
!include mfem/mfem_warning.md
