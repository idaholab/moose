# EquationSystem

!if! function=hasCapability('mfem')

The EquationSystem is responsible for defining and assembling the weak form of the PDE into an
[`mfem::Operator`](https://docs.mfem.org/html/classmfem_1_1Operator.html) used to solve an iteration
of the FE problem. This operator is passed to a linear or nonlinear solver as appropriate in a
[ProblemOperator.md], which handles the update of the
state of all variables (including any required nonlinear iterations).

!equation
{\left(\mathcal{L}(u), v\right)_{\Omega}=\left(f,v\right)_{\Omega}\,\,\,\forall v \in V}

Discretizing the trial variable $u$ by $u\approx u_h = \sum_i u_i \phi_i(\vec x)$,
and approximating the test space $V$ by a finite dimensional subspace spanned by
the basis $\{\varphi_i\}$, the weak form becomes

!equation
{\sum_{j}u_j\left(\mathcal{L}(\phi_j),\varphi_i\right)_{\Omega}=\left(f,\varphi_i\right)_{\Omega}}

after variation over the test variable $v$. This can be expressed in matrix form by
defining $A_{ij} = \left(\mathcal{L}(\phi_j), \varphi_i\right)_{\Omega}$ and
${b_i=\left(f,\varphi_i\right)_{\Omega}}$.

!equation
{\sum_j A_{ij} u_j = b_i}

[MFEMKernels](source/mfem/kernels/MFEMKernel.md) contribute domain integrators to the weak form, and
[MFEMIntegratedBCs](source/mfem/bcs/MFEMIntegratedBC.md) contribute boundary integrators to the weak
form. [`mfem::BilinearFormIntegrators`](https://mfem.org/bilininteg/) add contributions to
$A_{ij}(\varphi_i, \phi_j)$ and [`mfem::LinearFormIntegrators`](https://mfem.org/lininteg/) add
contributions to $b_i(\varphi_i)$ when assembled.

[MFEMKernels](source/mfem/kernels/MFEMKernel.md) can also contribute to domain integrators for
non-linear actions. This allows to form the residual $\mathcal{L}(u)$ for non-linear Newton's
method as shown below

!equation
{\mathbf{J}\left(\vec{u}_n\right) \delta \vec{u}_{n+1}=-\vec{R}\left(\vec{u}_n\right)}

!equation
{\vec{u}_{n+1}=\vec{u}_n+\delta \vec{u}_{n+1}}

where $\mathbf{J}$ is the Jacobian, and $\delta \vec{u}$ is the incremental solution.

## Global scalar variables

Each [MFEMGlobalScalarVariable.md] adds a single global unknown $s_k$, with one equation, to the
system. The blocks of the global scalar variables follow those of the finite element variables,
bordering the system as

!equation
\begin{bmatrix} A & B \\ C & D \end{bmatrix}
\begin{bmatrix} \vec{u} \\ \vec{s} \end{bmatrix}
=
\begin{bmatrix} \vec{b} \\ \vec{g} \end{bmatrix}

Kernels and boundary conditions coupling finite element and global scalar variables, such as
[MFEMDomainGlobalScalarCouplingKernel.md] and [MFEMBoundaryGlobalScalarCouplingBC.md], build a
linear form $l$, integrated over the domain or a boundary, on the space of the finite element
variable. One whose trial variable is the global scalar variable $s_k$ contributes $l(\varphi_i)$ to
the column $B_{ik}$, and one whose test variable is $s_k$ contributes $l(\phi_j)$ to the row
$C_{kj}$. Global scalar kernels, such as [MFEMGlobalScalarMassKernel.md] and
[MFEMGlobalScalarSourceKernel.md], contribute to $D$ and $\vec{g}$. Essentially constrained degrees
of freedom of the finite element variables are eliminated from $C$, moving their contributions to
$\vec{g}$, and the corresponding rows of $B$ are zeroed.

Each global scalar variable has one true degree of freedom, owned by rank 0, and its value is
replicated on every rank.

!if-end!

!else
!include mfem/mfem_warning.md
