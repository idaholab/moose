# Porous Viscoplasticity Stress Update

!syntax description /Materials/PorousViscoplasticityStressUpdate

`PorousViscoplasticityStressUpdate` implements the spherical, rate-sensitive porous viscoplasticity model of [!cite](Leblond:1994kl) (LPS). It is intended for materials in which creep or other Norton-type viscoplastic flow is coupled to void growth or collapse. The implementation solves the matrix hydrostatic stress, equivalent stress, and porosity together in a local nonlinear constitutive solve. Both AD and non-AD objects are available.

## Constitutive model

For creep mechanism $i$, the effective viscoplastic rate is written as a Norton law in terms of the LPS gauge stress,

\begin{equation}
  \dot{\epsilon}_{i} = C_i \Lambda_i^{n_i},
  \label{eq:norton}
\end{equation}

where $C_i$ is the material property supplied through [!param](/Materials/PorousViscoplasticityStressUpdate/coefficient), $n_i$ is the corresponding [!param](/Materials/PorousViscoplasticityStressUpdate/power), and $\Lambda_i$ is the gauge stress for that exponent. Multiple mechanisms can be supplied to one material by giving equal-length `coefficient` and `power` vectors. Their tensorial viscoplastic strain increments are summed in the same local constitutive update. An exactly zero coefficient disables that mechanism.

For spherical pores, each gauge stress satisfies

\begin{equation}
 F_i = \left(1+\frac{2f}{3}\right)\left(\frac{q}{\Lambda_i}\right)^2
 + f\left[h_i+\alpha_i h_i^{-1}\right]
 -1-\alpha_i f^2 = 0,
 \label{eq:gauge}
\end{equation}

with

\begin{equation}
 \alpha_i=\frac{n_i-1}{n_i+1}, \qquad
 h_i=\left[1+\frac{1}{n_i}\left(\frac{3|p_{\mathrm{eff}}|}{2\Lambda_i}\right)^{(n_i+1)/n_i}\right]^{n_i}.
\end{equation}

Here $q$ is the matrix equivalent stress, $f$ is porosity, and $p_{\mathrm{eff}}$ is the effective matrix hydrostatic stress. The MOOSE solid-mechanics convention used here is tension-positive. If [!param](/Materials/PorousViscoplasticityStressUpdate/additional_porosity_pressure) is supplied,

\begin{equation}
 p_{\mathrm{eff}} = p + p_{\mathrm{pore}},
\end{equation}

so a positive pore-pressure property increases the tensile hydrostatic driving stress. Derived models may provide a more detailed pressure closure while retaining the same LPS mechanics.

At zero porosity the gauge stress reduces to the equivalent stress, $\Lambda_i=q$, and the response recovers the corresponding dense Norton law. The $n=1$ gauge surface has a closed-form solution; other exponents use a safeguarded local root solve when hydrostatic loading is present.

## Porosity coupling

Porosity is part of the local constitutive solve rather than an explicit post-update correction. On the unconstrained branch, the end-of-substep porosity satisfies

\begin{equation}
 f_{k+1}=f_k+(1-f_{\mathrm{old}})\,\mathrm{tr}(\Delta\boldsymbol{\epsilon}^{vp}),
 \label{eq:porosity}
\end{equation}

where $f_k$ includes inelastic increments already accepted within the current stress update and $f_{\mathrm{old}}$ is the porosity at the beginning of the global timestep. [!param](/Materials/PorousViscoplasticityStressUpdate/minimum_porosity) supplies a lower active-set bound; when it is active, only the volumetric viscoplastic increment is constrained and deviatoric creep remains active.

The stress update still requires a stateful porosity material property named by [!param](/Materials/PorousViscoplasticityStressUpdate/porosity_name). A typical solid-mechanics calculation uses [PorosityFromStrain](PorosityFromStrain.md) to maintain that timestep-level property from the combined inelastic strain.

Optional porous-elasticity factors can be applied inside the same local solve,

\begin{equation}
 E(f)=E_{\mathrm{dense}}(1-a_E f), \qquad
 \nu(f)=\nu_{\mathrm{dense}}(1-a_\nu f).
\end{equation}

When either factor is nonzero, the elasticity tensor passed to this object must be the dense, isotropic tensor.

## Input and multiple creep laws

The `lps_multi.i` runnable test uses three simultaneous mechanisms with $n=1$, $3$, and $4.5$. The coefficient properties may depend on temperature, phase fraction, irradiation state, or other material quantities. For the AD object, variable-dependent coefficients should also be AD material properties.

!listing modules/solid_mechanics/test/tests/porous_viscoplasticity_stress_update/lps_multi.i block=Materials

Use `ADPorousViscoplasticityStressUpdate` with the AD solid-mechanics stress calculation and `PorousViscoplasticityStressUpdate` with the non-AD path. The AD implementation reconstructs the gauge-stress sensitivity after the scalar gauge solve. The non-AD implementation supplies an analytical consistent tangent for the local constitutive solve.

## Substepping

For difficult increments, set [!param](/Materials/PorousViscoplasticityStressUpdate/use_substepping) to `INCREMENT_BASED`. The local target is

`substep_strain_tolerance * max_inelastic_increment`.

With fixed increment-based substepping, the initial substep count is estimated from the elastic-trial state. With [!param](/Materials/PorousViscoplasticityStressUpdate/adaptive_substepping)=`true`, the calculation starts from accepted constitutive history and refines when a local solve fails or an accepted local increment exceeds the target. [!param](/Materials/PorousViscoplasticityStressUpdate/maximum_number_substeps) limits this refinement; exhausting the limit cuts the global timestep rather than accepting an unresolved constitutive step.

!listing modules/solid_mechanics/test/tests/porous_viscoplasticity_stress_update/lps_single_substepping.i block=Materials

For non-AD calculations using more than one local substep, the default full tangent differentiates the complete accepted substep path numerically. [!param](/Materials/PorousViscoplasticityStressUpdate/use_propagated_substep_tangent) can replace that replay with analytical state-sensitivity propagation on smooth scalar paths with constant isotropic elasticity. It falls back to the complete-path tangent when that restricted contract is not satisfied and should remain disabled in derived models that advance additional substep state unless they explicitly support it.

The local Newton, line-search, gauge-root, and reduced-porosity controls are advanced options. Their defaults are intended to be robust; they normally should not be changed to compensate for a poorly resolved global timestep.

!syntax parameters /Materials/PorousViscoplasticityStressUpdate

!syntax inputs /Materials/PorousViscoplasticityStressUpdate

!syntax children /Materials/PorousViscoplasticityStressUpdate

!bibtex bibliography
