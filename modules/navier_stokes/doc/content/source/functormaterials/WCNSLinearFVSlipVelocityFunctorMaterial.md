# WCNSLinearFVSlipVelocityFunctorMaterial

This material computes the slip velocity between a dispersed phase and the continuous phase for the
two-phase mixture model, and optionally the drift velocity derived from it, for the linear finite
volume discretization. It holds [MooseLinearVariableFV.md] velocities and evaluates the closure
without the derivatives the linear solve does not use. It is the same templated implementation as
[WCNSFV2PSlipVelocityFunctorMaterial.md], the automatic differentiation version for the nonlinear
finite volume discretization; see that page for the closure, the drag laws and their references.

!syntax parameters /FunctorMaterials/WCNSLinearFVSlipVelocityFunctorMaterial

!syntax inputs /FunctorMaterials/WCNSLinearFVSlipVelocityFunctorMaterial

!syntax children /FunctorMaterials/WCNSLinearFVSlipVelocityFunctorMaterial
