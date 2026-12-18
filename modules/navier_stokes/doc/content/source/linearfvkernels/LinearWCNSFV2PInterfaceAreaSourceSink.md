# LinearWCNSFV2PInterfaceAreaSourceSink

Sources and sinks of the interfacial area concentration transport equation, for the linear finite
volume discretization.

## The transport equation

With $\rho_d$, $\alpha_d$ and $\bm{u}_d$ the density, volume fraction
and velocity of the dispersed phase and $\dot m_d$ the mass transfer rate into it per unit mixture
volume:

\begin{equation}
\frac{\partial (\rho_d \xi)}{\partial t}
  + \nabla \cdot \left(\rho_d \bm{u}_d \xi\right)
  = \frac{1}{3}\frac{D\rho_d}{Dt}\xi
  + \frac{2}{3}\frac{\dot m_d}{\alpha_d}\xi
  + \rho_d\left(S_{RC} + S_{WE} + S_{TI}\right)
\end{equation}

This object assembles the right hand side only. The two terms on the left are the business of
[LinearFVTimeDerivative.md], given a [!param](/LinearFVKernels/LinearFVTimeDerivative/factor) of
$\rho_d$, and of [LinearWCNSFV2PScalarAdvection.md], given a
[!param](/LinearFVKernels/LinearWCNSFV2PScalarAdvection/density) of $\rho_d$ and the dispersed phase
velocity
$\bm{u}_d = \bm{u}_m + \bm{u}_{Md}$. Assembling the equation in any other form, in particular
without the density on both, is inconsistent with the sources computed here.

The averaged particle size common to both closure sets is
$d_b = \psi \alpha_d / \xi$, with $\psi = 6$ for spherical particles.
[!param](/LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink/model) selects the closure set for
the source terms: `hibiki-ishii`, the default, or `ishii-kim`, described below.

## Hibiki and Ishii

From [!cite](hibiki2000interface). There is no wake entrainment model in this formulation, so
$S_{WE} = 0$. With $\Pi$ the prefactor the two terms share,

\begin{equation}
\Pi = \left(\frac{\alpha_d}{\xi}\right)^{2}
      \frac{\epsilon^{1/3}}{d_b^{11/3}\left(\alpha_{d,max}-\alpha_d\right)}
\end{equation}

\begin{equation}
S_{RC} = -\Pi \Gamma_C \alpha_d^2
  \exp\left(-K_C \frac{d_b^{5/6}\rho_c^{1/2}\epsilon^{1/3}}{\sigma^{1/2}}\right)
\end{equation}

\begin{equation}
S_{TI} = \Pi \Gamma_B \alpha_d \left(1-\alpha_d\right)
  \exp\left(-K_B \frac{\sigma}{\rho_c d_b^{5/3}\epsilon^{2/3}}\right)
\end{equation}

with $\Gamma_C = 0.188$, $K_C = 0.129$, $\Gamma_B = 0.264$ and $K_B = 1.37$, the values given by the
reference and the defaults of this object. The packing factor divides, so both terms grow without
bound as the dispersed phase approaches its maximum.

## Ishii and Kim

From [!cite](ishiikim2001micro). With the mean bubble fluctuating velocity
$u_t = \epsilon^{1/3} d_b^{1/3}$ and the Weber number $We = \rho_c u_t^2 d_b / \sigma$:

\begin{equation}
S_{RC} = -\frac{1}{3\pi} C_{RC} u_t \xi^2
  \frac{1}{\alpha_{d,max}^{1/3}\left(\alpha_{d,max}^{1/3}-\alpha_d^{1/3}\right)}
  \left[1 - \exp\left(-C \frac{\alpha_{d,max}^{1/3}\alpha_d^{1/3}}
                              {\alpha_{d,max}^{1/3}-\alpha_d^{1/3}}\right)\right]
\end{equation}

\begin{equation}
S_{WE} = -\frac{1}{3\pi} C_{WE} u_r \xi^2 C_D^{1/3}
\qquad
S_{TI} = \frac{1}{18} C_{TI} u_t \frac{\xi^2}{\alpha_d}
  \left(1-\frac{We_{cr}}{We}\right)^{1/2}\exp\left(-\frac{We_{cr}}{We}\right)
\end{equation}

with $C_{RC} = 0.004$, $C_{WE} = 0.002$, $C_{TI} = 0.085$, $C = 3.0$, $We_{cr} = 6.0$ and
$\alpha_{d,max} = 0.75$. As the reference specifies, the breakage rate is zero below the critical
Weber number.

The terminal velocity and the drag coefficient are mutually
implicit: $u_r$ depends on $C_D$, and $C_D$ on $Re_D = \rho_c u_r d_b (1-\alpha_d)/\mu_c$.
Eliminating $C_D$ leaves the scalar equation

!equation
u_r \left(1 + \frac{1}{10}\left(B u_r\right)^{3/4}\right) = T,
\qquad B = \frac{\rho_c d_b (1-\alpha_d)}{\mu_c},
\qquad T = \frac{B}{24}\frac{d_b g \left|\rho_c - \rho_d\right|}{3\rho_c}

whose left hand side is zero at the origin, increasing and convex, so the root is unique and lies
in $[0, T]$ because the bracket factor is at least one. It is solved by Newton iteration started
from $T$: by convexity every iterate stays at or above the root and they decrease monotonically
onto it, so no safeguard is needed.

The material derivative of the dispersed phase density is
$\partial\rho_d/\partial t + \bm{u}_d\cdot\nabla\rho_d$. The convective part is formed from the
gradient of [!param](/LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink/rho_d), and the time
derivative is supplied through
[!param](/LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink/rho_d_dot), so that it matches the
time integrator the equation is assembled with, for instance as the `dot()` of an auxiliary
variable holding $\rho_d$. Left unset, the dispersed phase density is taken as constant in time.

## Treatment of the nonlinearity

Both closure sets are evaluated from the previous iterate $\xi_{old}$. Moving the right hand side
to the left, the terms are split between the diagonal and the right hand side so that the diagonal
coefficient is never negative:

- The coalescence sinks are non-positive by construction, so $-\rho_d (S_{RC}+S_{WE})/\xi_{old}$ is
  added to the diagonal.
- The non-negative breakage source $\rho_d S_{TI}$ stays on the right hand side.
- The expansion and phase change coefficients, $-\frac{1}{3}\frac{D\rho_d}{Dt}$ and
  $-\frac{2}{3}\frac{\dot m_d}{\alpha_d}$, carry no sign of their own. Each one's positive part is
  added to the diagonal and its negative part, multiplied by $\xi_{old}$, goes to the right hand
  side.

The split is a linearization, not an approximation: at convergence $\xi = \xi_{old}$ and it
reproduces the equation exactly.

## Guards

The following guards are the only departures from the reference.

- $\alpha_d$ is clamped into $[0, \alpha_{d,max}]$ before any use, so the packing factors cannot
  change sign.
- If $\alpha_d = 0$, $\xi \leq 0$ or the mean particle size $d_b$ is below $10^{-30}$ there is no
  interface to coalesce or break, and all three source terms are set to zero. The size floor keeps
  the coalescence prefactor $d_b^{-11/3}$ from overflowing.
- The packing differences $\left(\alpha_{d,max}-\alpha_d\right)$ and
  $\left(\alpha_{d,max}^{1/3}-\alpha_d^{1/3}\right)$ are floored at $10^{-8}$, capping the
  divergence exactly at the packing limit.
- $C_D$, and with it $S_{WE}$, is set to zero when $Re_D \leq 10^{-8}$.
- The phase change term, which divides by $\alpha_d$, is dropped where $\alpha_d \leq 10^{-10}$.

!alert note
The nonlinear counterpart of this kernel, [WCNSFV2PInterfaceAreaSourceSink.md], computes the same
Hibiki and Ishii sources but does not offer the Ishii and Kim closure. The two kernels also treat
phase change differently. Below a cutoff void fraction, the nonlinear kernel relaxes the
interfacial area toward $6\alpha_d/d_p$, the area of spherical bubbles of a prescribed diameter
$d_p$, so it can create interfacial area where there was none. This kernel uses only the
$\frac{2}{3}\frac{\dot m_d}{\alpha_d}\xi$ term, which is proportional to $\xi$: it grows the area
of the particles already present, but creates no area where $\xi = 0$.

!syntax parameters /LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink

!syntax inputs /LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink

!syntax children /LinearFVKernels/LinearWCNSFV2PInterfaceAreaSourceSink
