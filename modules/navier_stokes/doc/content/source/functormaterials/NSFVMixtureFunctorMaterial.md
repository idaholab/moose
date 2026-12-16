# NSFVMixtureFunctorMaterial

!syntax description /FunctorMaterials/NSFVMixtureFunctorMaterial

This material is mainly used in multiphase modeling.
Given a phase fraction functor [!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/phase_1_fraction) ($\lambda_1$)
and two vectors of (functor) properties [!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/phase_1_names) and
[!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/phase_2_names), named generically $p_{i,1}$ and $p_{i,2}$, respectively,
the material computes the phase-weighted average of the property as follows:

\begin{equation}
p_i = \lambda_1 p_{i,1} + (1 - \lambda_1) p_{i,2} \,,
\end{equation}

where we assume that $\lambda_2 = 1 - \lambda_1$.
The name of the output properties can be defined using the [!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/prop_names) parameter.

The properties listed in [!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/mass_weighted_prop_names)
are averaged by mass instead, with the phase densities $\rho_1$ and $\rho_2$ given by
[!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/phase_1_density) and
[!param](/FunctorMaterials/NSFVMixtureFunctorMaterial/phase_2_density):

\begin{equation}
p_i = \frac{\lambda_1 \rho_1 p_{i,1} + (1 - \lambda_1) \rho_2 p_{i,2}}{\lambda_1 \rho_1 + (1 - \lambda_1) \rho_2} \,.
\end{equation}

This is the weighting a specific heat needs, so that the mixture density times the mixture specific
heat is the sum of the phase heat capacities per unit volume.

!syntax parameters /FunctorMaterials/NSFVMixtureFunctorMaterial

!syntax inputs /FunctorMaterials/NSFVMixtureFunctorMaterial

!syntax children /FunctorMaterials/NSFVMixtureFunctorMaterial
