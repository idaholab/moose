# SubChannel Theory

## Introduction

&nbsp;

The diversity of the reactor Gen-IV designs necessitates design, maintenance and support (M&S) software that permits flexible multi-physics capabilities. MOOSE, the Multi-physics Object Oriented Simulation Environment, a parallel computational framework targeted at the solution of coupled, nonlinear partial differential equations (PDEs) that often arise in simulation of nuclear processes. The main advantage of the MOOSE framework is that its a flexible finite element and finite volumes tool in which multiple physics solvers can naturally be coupled. Gen-IV reactors present a significant challenge in their analysis due to their complexity, innovations, and new design features ensuring physics-based passive safety notably. Developing novel nuclear reactor designs and ensuring their safety under normal operating conditions, operational transients, anticipated operational occurrences, design basis accidents (DBA) etc. required the development of novel computational tools. These codes solve the various physics related to nuclear reactors. Neutronics, fuel performance, and thermal-hydraulics, form the primary set of physics that needs to be resolved.

Subchannel codes are thermal-hydraulic codes that offer an efficient compromise for the simulation of a nuclear reactor core, between CFD and system codes. They use a quasi-3D model formulation and allow for a finer mesh than system codes without the high computational cost of CFD. That's why thermal-hydraulic  analysis of  a nuclear reactor core is often performed using the subchannel type of codes to estimate the various thermal-hydraulic safety margins and the various quantities of interest. The safety margins and the operating power limits of the nuclear reactor core under different conditions, i.e., system pressure, coolant inlet temperature, coolant flow rate, thermal power, and their distributions are considered as the key parameters for subchannel analysis [!cite](SHA1980).

## Governing Equations

!! Intentional comment to provide extra spacing

The subchannel thermal-hydraulic analysis is based on the conservation equations of mass, linear momentum and energy on the specified control volumes. The control volumes are connected in both axial and radial directions to capture the three dimensional effects of the flow geometry. The subchannel control volumes are shown in [ControlVolume] from [!cite](todreas2021nuclear2).

!media subchannel/getting_started/ControlVolume.png
    style=width:90%;margin-bottom:2%;margin:auto;
    id=ControlVolume
    caption=Square Lattice subchannel control volume

The subchannel equations are derived by integrating and averaging the conservation equations over the subchannel control volumes.

### Mass conservation equation

!! Intentional comment to provide extra spacing

\begin{equation}
\label{mass-conservation-equation}
\frac{d\rho_i}{dt} V_i +\Delta \dot{m_i}+\sum_{j} w_{ij} = 0,
\end{equation}

where *i* is the subchannel index and *j* the index of the neighbor subchannel. $\Delta$ refers to the difference between the inlet and outlet of the control volume in the axial direction. $\dot{m_i}[kg/sec]$ is the mass flow rate of subchannel *i* in the axial direction.  $w_{ij}[kg/sec]$ is the diversion crossflow in the lateral direction from subchannel *i* to neighboring subchannel *j*, resulting from local pressure differences between the two subchannels.

### Axial momentum conservation equation

!! Intentional comment to provide extra spacing

\begin{equation}
\label{conservation-axial-momentum}
\frac{d\dot{m_i}}{dt}\Delta Z+ \Delta(\frac{\dot{m_i}^2}{S_i \rho_i}) + \sum_{j}w_{ij} U^\star =
-S_i \Delta P_i+ Friction_i + Drag_{ij} - g  \rho_i  S_i \Delta Z
\end{equation}

In addition to the temporal term in the left hand side there is the change of momentum in the axial direction $\Delta(\frac{\dot{m_i}^2}{S_i^z \rho_i})$ and the inertia transfer between subchannels due to diversion crossflow $\sum_{j}w_{ij} U^\star$. $U^*$ is the axial velocity of the donor cell and $- g \rho_i S_i \Delta z$ represents the gravity force, where $g$ is the acceleration of gravity. It is assumed that gravity is the only significant body force in the axial momentum equation. The donor cell is the cell from which crossflow flows out of and depends on the sign of $w_{ij}$. If it is positive, the donor cell is *i* and if it is negative, the donor cell is *j*. Henceforward donor cell quantities will be denoted with the star ($^*$) symbol. $Friction_i$ is caused by fluid/pin interface and may also include possible local form loss due to spacers/mixing-vanes. $Drag_{ij}$ is caused by viscous stresses at the interface between subchannels *i* and *j*.

### Lateral momentum conservation equation

!! Intentional comment to provide extra spacing

\begin{equation}
\label{lateral-momentum}
\frac{dw_{ij}}{dt} L_{ij} + \frac{L_{ij}}{\Delta Z} \Delta (w_{ij} \bar{U}) = - S_{ij}  \Delta P_{ij} + Friction_{ij}
\end{equation}

Here $g_{ij}$ is the gap between subchannels *i,j* and $\Delta Z$ the height of the control volume. Lateral pressure gradient ($\Delta P_{ij} / L_{ij}$) across the subchannels and/or forced mixing between subchannels owing to mixing vanes and spacer grids is the driving force behind diversion crossflow $w_{ij}$. $L_{ij}$ is the distance between the centers of subchannels *i,j*. $\bar{U_{ij}}$ is the average axial velocity of the two subchannels. The overall friction loss term $Friction_{ij}$ encompasses all the viscous effects and form losses associated with momentum exchange between the fluid and the wall due to the fluid motion through the gap.

### Enthalpy conservation equation

!! Intentional comment to provide extra spacing

\begin{equation}
\label{enthalpy-conservation}
\frac{d\left\langle \rho h\right\rangle_i }{dt}V_i + \Delta (\dot{m_i} h_i)  + \sum_{j} w_{ij} h^\star  + h'_{ij} = q'_i \Delta Z
\end{equation}

For a single-phase fluid, dissipation due to viscous stresses can be neglected and the total derivative of pressure (work of pressure) set to zero. Also there is no volumetric heat source due to moderation since heat is mainly transferred to the fluid through the fuel pins surface. $h'_{ij}$ is the turbulent enthalpy transfer between subchannels *i,j* and $q'_i$ is the average linear power $[\frac{kW}{m}]$ going into the control volumes of subchannel *i* from the fuel pins.

## Closure Models

!! Intentional comment to provide extra spacing

### Axial direction friction term

!! Intentional comment to provide extra spacing

\begin{equation}
Friction_i = -\frac{1}{2} K_i \frac{\dot{m_i} |\dot{m_i}|}{S_{i} \rho_i }
\end{equation}

where $K_{i} = [\frac{f_w}{Dhy_i} \Delta Z + k_i]$ is an overall axial loss coefficient encompassing local concentrated form losses $k_i$ due to the changing of the flow area or due to the narrowing of the surface area and frictional losses $\frac{f_w}{Dhy_i} \Delta Z$ due to fluid/pin interaction. $S_{i}$ is the axial flow area, $f_w = 4f$ is the Darcy friction factor and $Dhy_i = \frac{4 S_i}{P_w}$ is the hydraulic diameter.

### Lateral direction friction term

!! Intentional comment to provide extra spacing

\begin{equation}
Friction_{ij}  =  -\frac{1}{2} g_{ij} \Delta Z K_{ij} \rho_{} |u_{ij}| u_{ij} = - \frac{1}{2}K_{ij} \frac{w_{ij}|w_{ij}|}{S_{ij} \bar{\rho}}.
\end{equation}

where $K_{ij}$ is an overall loss coefficient encompassing lateral concentrated form and friction losses and $S_{ij}$ the lateral flow area between subchannel *i* and subchannel *j*: $S_{ij} = \Delta Z g_{ij}$. Unlike the starred quantities, $\bar{\rho}$ is not a donor-cell value: it is evaluated at the gap, the interface shared by subchannels *i* and *j*, as the mean of the two subchannel densities, $\bar{\rho} = (\rho_i + \rho_j)/2$.

### Friction factor

!! Intentional comment to provide extra spacing

The MATRA based friction factor for assemblies with bare pins in a quadrilateral lattice [!cite](KIT) is presented below. For Reynolds number ranges below $Re = 5000$, where the MATRA correlation is not applicable, SCM applies a custom extension that keeps the friction factor continuous at the transition to the MATRA correlation:

\begin{equation}
Re_c = \left(\frac{64}{0.316}\right)^{4/3},
\quad
\eta = \frac{Re - Re_c}{5000 - Re_c},
\quad
w = 3 \eta^2 - 2 \eta^3
\end{equation}

\begin{equation}
f_w \rightarrow
\begin{cases}
64, & Re < 1\\
\frac{64}{Re}, &1 \leq Re < Re_c\\
(1 - w)\frac{64}{Re} + w 0.316 Re^{-0.25}, &Re_c \leq Re < 5000\\
0.316 Re^{-0.25}, &5000 \leq Re < 30000\\
0.184 Re^{-0.20}, &30000 \leq Re < 1e6
\end{cases}
\end{equation}

Additional friction factor models are implemented as follows:

- Quadrilateral assembly with bare pins: Chapter 9.6 Pressure drop in rod bundles [!cite](todreas2021nuclear1).
- Triangular assembly with bare pins: Chapter 9.6 Pressure drop in rod bundles [!cite](todreas2021nuclear1), The upgraded Cheng and Todreas correlation for pressure drop in hexagonal wire-wrapped rod bundles [!cite](chen2018upgraded).
- Triangular assembly with wire-wrapped pins: Chapter 9.6 Pressure drop in rod bundles [!cite](todreas2021nuclear1), The upgraded Cheng and Todreas correlation for pressure drop in hexagonal wire-wrapped rod bundles [!cite](chen2018upgraded).

### Turbulent momentum transfer

!! Intentional comment to provide extra spacing

The transfer of axial momentum due to turbulence is modelled as follows:

\begin{equation}
Drag_{ij} = -C_{T}\sum_{j} w_{ij}'\Delta U_{ij } = -C_{T}\sum_{j} w'_{ij}\bigg[ \frac{\dot{m_i}}{\rho_iS_i} - \frac{\dot{m_j}}{\rho_j S_j}\bigg].
\end{equation}

where $C_{T}$ is a turbulent modeling parameter.

### Turbulent enthalpy transfer

!! Intentional comment to provide extra spacing

The transfer of enthalpy due to turbulence is modelled as follows:

\begin{equation}
h_{ij}' = \sum_{j} w_{ij}'\Delta h_{ij} = \sum_{j} w'_{ij}\big[ h_i - h_j  \big].
\end{equation}

### Turbulent crossflow

!! Intentional comment to provide extra spacing

\begin{equation}
w_{ij}' = \beta S_{ij} \bar{G}, ~\frac{dw_{ij}'}{dz} = \frac{w_{ij}'}{\Delta Z}=\beta g_{ij} \bar{G}.
\end{equation}

where $\beta$ is the turbulent mixing parameter or thermal transfer coefficient and $\bar{G}$ is the average mass flux of the adjacent subchannels, the total mass flow rate of the two subchannels over their total flow area, averaged over the inlet and outlet faces of the cell:

\begin{equation}
\label{mixing-mass-flux}
\bar{G}_{ij,k} = \frac{1}{2}\left[\frac{\dot{m}_{i,k-1} + \dot{m}_{j,k-1}}{S_{i,k-1} + S_{j,k-1}} + \frac{\dot{m}_{i,k} + \dot{m}_{j,k}}{S_{i,k} + S_{j,k}}\right].
\end{equation}

The $\beta$ term is the tuning parameter for the mixing model. Physically, it is a non-dimensional coefficient that represents the ratio of the lateral mass flux due to mixing to the axial mass flux. It is used to model the effect of the unresolved scales of motion that are produced through the averaging process. In single-phase flow no net mass exchange occurs, both momentum and energy are exchanged between subchannels, and their rates of exchange are characterized in terms of hypothetical turbulent interchange flow rates ($w_{ij}^{'H},w_{ij}^{'M}$) [!cite](todreas2021nuclear2), for enthalpy and momentum respectively. For this unresolved turbulent interchange model, the approximation that the rate of turbulent exchange for energy and momentum are related as follows is adopted: $w'_{ij} = w_{ij}^{'H} = w_{ij}^{'M} / C_T$.

The mixing closure provides only this unresolved turbulent interchange coefficient. Friction closures enter the axial and lateral momentum equations through the pressure-drop terms, and heat-transfer closures enter the energy equation through pin/duct heat addition. When a mixing closure requires local flow information such as a friction factor, the selected friction closure is used internally by that empirical mixing correlation; otherwise $\beta$ is coupled to the governing equations only through $w'_{ij}$ and the optional $C_T$ momentum scaling above.

### Sweep flow

!! Intentional comment to provide extra spacing

The turbulent interchange relation above is not applicable to wire-wrap sweep flow. In wire-wrapped triangular assemblies, sweep flow represents a directed peripheral enthalpy transport induced by the wire wrap. SCM applies the sweep-flow coefficient only in the triangular-assembly energy equation, where the term transports enthalpy between edge and corner subchannels. It is not included in the momentum exchange term and is not scaled by $C_T$; equivalently, SCM does not currently model a corresponding momentum sweep-flow closure.

 Additional turbulent mixing parameters are implemented as follows:

- Quadrilateral assembly with bare pins: A scale analysis of the turbulent mixing rate for various Prandtl number flow fields in rod bundles eq 25,Kim and Chung (2001) [!cite](kim2001scale), Modeling of flow blockage in a liquid metal-cooled reactor subassembly with a subchannel analysis code eq 19, Jeong et. al (2005)[!cite](jeong2005modeling).
- Triangular assembly with bare pins: A scale analysis of the turbulent mixing rate for various Prandtl number flow fields in rod bundles eq 25,Kim and Chung (2001) [!cite](kim2001scale).
- Triangular assembly with wire-wrapped pins: Hydrodynamic models and correlations for bare and wire-wrapped hexagonal rod bundles—bundle friction factors, subchannel friction factors and mixing parameters, Cheng and Todreas [!cite](cheng1986hydrodynamic).

### Calibrated parameter values

!! Intentional comment to provide extra spacing

$\beta$ has been calibrated for quadrilateral assemblies using data from the 2x3 air-water facility that was operated by Kumamoto university. The purpose of that facility was to quantify the effects of mixing and void drift [!cite](SADATOMI). In these experiments, the turbulent mixing rates and the fluctuations of static pressure difference between subchannels were measured. The author derived a way to use the die concentration measurements, in order to calculate  the turbulent mixing rates ($w_{ij}'$) between subchannels [!cite](SADATOMI2).

It is important to note that the mixing coefficient is simply a tuning parameter that will depend on the specific geometry of the facility being modeled. This facility is a square lattice, but the geometry is much larger than that of a typical PWR pin-lattice geometry. Nevertheless this study is useful for showing that the code is capable of predicting the correct mixing rate if it is calibrated correctly.

After calibrating the turbulent diffusion coefficient $\beta$ we turned our attention to the turbulent modeling parameter $C_{T}$. This is a tuning parameter that informs on how much momentum is transferred/diffused between subchannels, due to turbulence. The CNEN 4x4 test [!cite](Marinelli) performed at Studsvik laboratory for studying the flow mixing effect between adjacent subchannels was chosen to tune this parameter. This experiment consists in velocity and temperature measurements taken at the outlet of a 16-pin assembly test section. Analysis of the velocity distribution at the exit of the assembly can be used to calibrate the turbulent parameter $C_{T}$.

For quadrilateral assemblies: $C_{T} = 2.6$, $\beta = 0.006$ [!cite](kyriakopoulos2022development).

## Discretization

### Time grid discretization

SCM uses a first-order backward Euler discretization for all time-derivative terms. These terms are
evaluated at the downstream node of each axial control volume. Because this time discretization is
implemented directly by SCM, selecting a MOOSE time integrator other than `ImplicitEuler` does not
change it; SCM issues a warning when another time integrator is requested.

### Spatial discretization

The collocated discretization of the variables is presented in [fig:dis] . $i,j$ are the subchannel indexes. $ij$ is the name of the gap between subchannels $i,j$. $k$ is the index in the axial direction.

!media subchannel/getting_started/dis.png
    style=width:60%;margin-bottom:2%;margin:auto;
    id=fig:dis
    caption=Subchannel collocated discretization.

All variables are stored on the axial nodes, which are the faces of the axial cells: cell $k$ of
subchannel $i$ spans nodes $k-1$ and $k$. The mass flow rate, pressure, enthalpy, temperature,
density, viscosity, flow area, and wetted perimeter are face values. The diversion and turbulent
crossflows $w_{ij,k}$ and $w'_{ij,k}$, the net crossflow `SumWij`, the pressure drop `DP`, and the
friction factor `ff` are cell-center quantities of cell $k$, stored at its top node $k$.

Axial fluxes are evaluated directly from face values, for example $\dot{m}_{i,k} h_{i,k}$ in the
enthalpy equation and $\dot{m}_{i,k}^2 / (S_{i,k} \rho_{i,k})$ in the axial momentum equation.
Terms that act over a cell, such as diversion crossflow, turbulent mixing, sweep flow, friction,
and gravity, use face quantities interpolated to the cell center,

\begin{equation}
\phi_{i,k-1/2} = \alpha \phi_{i,k-1} + (1 - \alpha) \phi_{i,k},
\end{equation}

where $\alpha$ is the weight of the bottom face, set by
[!param](/Problem/TriSubChannel1PhaseProblem/interpolation_scheme), `central_difference` by default.
The enthalpy equation uses
[!param](/Problem/TriSubChannel1PhaseProblem/enthalpy_interpolation_scheme) instead when it is
set:

\begin{equation}
\label{interpolation-weight}
\alpha =
\begin{cases}
1, & \texttt{upwind}\\
0, & \texttt{downwind}\\
0.5, & \texttt{central\_difference}\\
1 - \dfrac{1}{Pe} + \dfrac{e^{-Pe}}{1 - e^{-Pe}}, & \texttt{exponential},\ Pe > 0
\end{cases}
\end{equation}

The `exponential` weight follows from the exponential profile of steady one-dimensional
advection-diffusion. For $Pe < 0$ it is $1 - \alpha(|Pe|)$, and for $|Pe| < 10^{-6}$ the series
limit $0.5 + Pe/12$ is used. The cell Peclet number depends on the equation:

- axial momentum: $Pe = \operatorname{sign}(\dot{m}) / \left[\frac{1}{2}\left(f_w \Delta Z/Dhy + k_i\right)\right]$, from the friction and form loss of the cell;
- enthalpy: $Pe = \operatorname{sign}(\dot{m})\, \dot{m}\, Dhy\, c_p / (k\, S)$;
- lateral momentum and the inlet-to-outlet interpolation of $\bar{\rho}$: the fixed value
  $Pe = 0.5$, so $\alpha \approx 0.54$ for `exponential`;
- axial heat conduction, for $k/c_p$ and the flow area of each face: $Pe = 0$, so $\alpha = 0.5$ for `exponential`.

The quantities used to evaluate these Peclet numbers are themselves interpolated with $Pe = 0.5$.
The enthalpy Peclet number is evaluated for each subchannel cell, so the two subchannels of a gap
generally have different weights.
The interpolation scheme does not change the axial mass and enthalpy fluxes. Radial heat conduction
through gap $ij$ is also a cell-center term,

\begin{equation}
\left(\frac{k}{c_p}\right)_{ij,k-1/2} \frac{S_{ij,k} \eta_{ij}}{L_{ij}} \left(h_{i,k-1/2} - h_{j,k-1/2}\right),
\end{equation}

where $(k/c_p)_{ij,k-1/2}$ is the harmonic mean of the cell-center $k/c_p$ of the two
subchannels, $\eta_{ij}$ is the conduction shape factor, and $L_{ij}$ is the centroid distance.
The weight applies to the lateral terms of the enthalpy equation; [enthalpy-dis] lists how each
term is centered. With `central_difference` for the flow equations, the schemes of the enthalpy
equation give:

| `enthalpy_interpolation_scheme` | $\alpha$ | Order in $\Delta Z$ | Axial-sweep segregated | Implicit solves |
| --- | --- | --- | --- | --- |
| `upwind` | 1 | 1 | lateral terms from the level below | same enthalpy as the axial-sweep solve: the lateral terms act only on the level below, except axial conduction |
| `downwind` | 0 | 1 | lateral terms on the outlet: own subchannel solved, neighbors from the current iterate | lateral terms on the outlet unknowns |
| `central_difference` | 0.5 | 2, 1 where axial conduction is significant | half from the level below, half on the outlet as for `downwind` | half on the level below, half on the outlet unknowns |
| `exponential` | from $Pe$ | 1 | fraction $\alpha$ from the level below, $1 - \alpha$ on the outlet as for `downwind` | fraction $\alpha$ on the level below, $1 - \alpha$ on the outlet unknowns |

The cell Peclet number of `exponential` does not depend on $\Delta Z$, so its weight does not
approach 0.5 under mesh refinement. The scheme is first order, with an error that grows with
$\lvert \alpha - 0.5 \rvert$: close to `central_difference` at small $Pe$ and to `upwind` at large
$Pe$. In the triangular assembly, `central_difference` is first order where axial conduction is
significant, since the axial conduction term balances the volume around the outlet node rather than
the cell (see the axial heat conduction below). In the axial-sweep segregated solve, axial
conduction lags the enthalpy of the node above for every scheme.

Axial heat conduction is written in enthalpy, with $k/c_p$ and the flow area interpolated
to the faces of the cell. The explicit and implicit solvers use the same weight $\alpha$ for these
terms. The axial conduction fluxes are evaluated between adjacent nodes,
$(h_k - h_{k-1})/\Delta Z_k$ and $(h_{k+1} - h_k)/\Delta Z_{k+1}$, which sit at the centers of cells
$k$ and $k+1$. The conduction term of row $k$ is therefore the balance of the volume between those
centers around node $k$, not of cell $k$. This makes the enthalpy equation first order in
$\Delta Z$ where axial conduction is significant, for every interpolation scheme. A balance over
cell $k$ needs the conduction fluxes at its nodes. The central node gradient
$(h_{k+1} - h_{k-1}) / (z_{k+1} - z_{k-1})$ gives that balance but does not damp node-to-node
oscillations of the enthalpy; the compact stencil does.

- Conservation of mass:

\begin{equation}
\label{mass-dis}
\dot{m}_{i,k} - \dot{m}_{i,k-1} = - \sum_{j} w_{ij,k} - \frac{\rho_{i,k}^{n+1}V_{i,k} - \rho_{i,k}^n V_{i,k}}{\Delta t}
\end{equation}

    - The above equation can be written in matrix form as follows:

\begin{equation}
\begin{bmatrix}
1 & 0 & ... & 0\\
-1 & 1 & ... & 0 \\
: & : & ... & : \\
0 & ... &-1 & 1
\end{bmatrix}
\times
\begin{bmatrix}
\dot{m_{0,1}}  \\
\dot{m_{0,2}} \\
: \\
\dot{m_{i,k - 1}} \\
\dot{m}_{i,k}
\end{bmatrix} =
\begin{bmatrix}
\dot{m_{0,0}} - \sum_{j} w_{0j,1} - \frac{\rho_{0,1}^{n+1}V_{0,1} - \rho_{0,1}^n V_{0,1}}{\Delta t}\\
    - \sum_{j} w_{0j,2} - \frac{\rho_{0,2}^{n+1}V_{0,2} - \rho_{0,2}^n V_{0,2}}{\Delta t} \\
: \\
    - \sum_{j} w_{ij,k} - \frac{\rho_{i,k}^{n+1}V_{i,k} - \rho_{i,k}^n V_{i,k}}{\Delta t} \\
\end{bmatrix}
\end{equation}

Let $\ell$ denote the current flow-linearization iteration and let $\vec{b}_{m,\mathrm{in}}$
contain the known block-inlet mass flow in the first row for each channel and zero in the remaining
rows. Also define $D_V=\operatorname{diag}(V_{i,k}/\Delta t)$. In the monolithic flow solve,
neither crossflow nor new-time density is lagged, so the mass equation is

\begin{equation}
\label{mass-dis3}
\boldsymbol{M_{mm}} \vec{\dot{m}}^{(\ell+1)} +
\boldsymbol{M_{mw}}\vec{w}^{(\ell+1)} =
\vec{b}_{m,\mathrm{in}} - D_V
\left(\vec{\rho}^{(\ell+1)}-\vec{\rho}^{n}\right).
\end{equation}

In the transient monolithic solve, enthalpy is fixed during each flow solve. The new-time density
is therefore linearized about the current flow iterate. The solver pressure $P=p-p_{\mathrm{exit}}$
has the same increment as the absolute pressure $p$, so

\begin{equation}
\left(\frac{\partial \rho}{\partial p}\right)_h =
\left(\frac{\partial \rho}{\partial p}\right)_T -
\left(\frac{\partial \rho}{\partial T}\right)_p\,
\frac{\left(\frac{\partial h}{\partial p}\right)_T}
{\left(\frac{\partial h}{\partial T}\right)_p}.
\label{density-pressure-derivative}
\end{equation}

and

\begin{equation}
\label{density-pressure-linearization}
\rho_{i,k}^{(\ell+1)} \approx \rho_{i,k}^{(\ell)} +
\left(\frac{\partial \rho}{\partial p}\right)_{h,i,k}^{(\ell)}
\left(P_{i,k}^{(\ell+1)}-P_{i,k}^{(\ell)}\right).
\end{equation}

Substitution of [density-pressure-linearization] into [mass-dis3] gives the intermediate mass-flow
equation

\begin{equation}
\begin{aligned}
\dot{m}_{i,k}^{(\ell+1)} ={}& \dot{m}_{i,k-1}^{(\ell+1)}
- \sum_j w_{ij,k}^{(\ell+1)}
- \frac{V_{i,k}}{\Delta t}\left(\rho_{i,k}^{(\ell)}-\rho_{i,k}^{n}\right) \\
&- \frac{V_{i,k}}{\Delta t}
\left(\frac{\partial \rho}{\partial p}\right)_{h,i,k}^{(\ell)}
\left(P_{i,k}^{(\ell+1)}-P_{i,k}^{(\ell)}\right).
\end{aligned}
\label{mass-density-to-mdot}
\end{equation}

The pressure block is defined by its action on a pressure vector,

\begin{equation}
\left(\boldsymbol{M_{mp}}^{(\ell)}\vec{P}\right)_{i,k} =
\frac{V_{i,k}}{\Delta t}
\left(\frac{\partial \rho}{\partial p}\right)_{h,i,k}^{(\ell)} P_{i,k},
\label{mass-pressure-block}
\end{equation}

for rows whose downstream pressure is an unknown. The right-hand side of the mass equation is
modified by the same linearization:

\begin{equation}
\vec{b}_m^{(\ell)} = \vec{b}_{m,\mathrm{in}}
- D_V\left(\vec{\rho}^{(\ell)}-\vec{\rho}^{n}\right)
+ \boldsymbol{M_{mp}}^{(\ell)}\vec{P}^{(\ell)}.
\label{mass-rhs}
\end{equation}

Thus the linearization modifies both the matrix and $\vec{b}_m$; the
$\boldsymbol{M_{mp}}^{(\ell)}\vec{P}^{(\ell)}$ correction makes the Taylor approximation recover
the current-iterate density when $\vec{P}^{(\ell+1)}=\vec{P}^{(\ell)}$.

Moving the new pressure contribution in [mass-density-to-mdot] to the left-hand side gives the
first block row of the monolithic solver:

\begin{equation}
\label{mass-dis-monolithic}
\boldsymbol{M_{mm}}\vec{\dot{m}}^{(\ell+1)} +
\boldsymbol{M_{mp}}^{(\ell)}\vec{P}^{(\ell+1)} +
\boldsymbol{M_{mw}}\vec{w}^{(\ell+1)} = \vec{b}_m^{(\ell)}.
\end{equation}

Here $\boldsymbol{M_{mp}}$ is assembled when density and energy are computed in a transient
monolithic solve and is zero for a steady solve. Its entries may also vanish for fluid models
without pressure-dependent density or enthalpy. For fluids with a nonzero constant-enthalpy
pressure derivative, the block captures an $\mathcal{O}(1/\Delta t)$ pressure-density coupling that
would otherwise remain in the outer fixed-point iteration. In the current
[PBSodiumFluidProperties.md] model, both $(\partial \rho / \partial p)_T$ and
$(\partial h / \partial p)_T$ are zero, so $\boldsymbol{M_{mp}}=0$.

In [mass-dis], $V_{i,k} = S_{i,k-1}\,\Delta Z$ is evaluated with the flow area of the inlet face of
the cell.

The other equations are given below in the form the implicit algorithms assemble them, with
$\phi_{k-1/2}$ the cell-center interpolation above and $\ell$ the current flow-linearization
iterate. In each sum over the neighbors $j$ of subchannel $i$, $w_{ij}$ is positive out of $i$.

- Conservation of linear momentum in the axial direction:

\begin{equation}
\label{axial-momentum-dis}
\begin{aligned}
&\frac{\Delta Z}{\Delta t}\left(\dot{m}_{i,k} - \dot{m}_{i,k}^{n}\right)
+ \frac{\dot{m}_{i,k}^{\ell}}{S_{i,k}\rho_{i,k}}\,\dot{m}_{i,k}
- \frac{\dot{m}_{i,k-1}^{\ell}}{S_{i,k-1}\rho_{i,k-1}}\,\dot{m}_{i,k-1}
+ \sum_{j} w_{ij,k}^{\ell}\,\frac{\dot{m}_{d,k-1/2}}{S_{d,k-1/2}\,\rho_{d,k-1/2}} \\
&+ C_{T}\sum_{j} w_{ij,k}'^{\,\ell}\left(\frac{\dot{m}_{i,k-1/2}}{S_{i,k-1/2}\,\rho_{i,k-1/2}}
- \frac{\dot{m}_{j,k-1/2}}{S_{j,k-1/2}\,\rho_{j,k-1/2}}\right)
+ \frac{1}{2} K_{i,k}\,\frac{\left|\dot{m}_{i,k-1/2}^{\ell}\right|}{S_{i,k-1/2}\,\rho_{i,k-1/2}}\,
\dot{m}_{i,k-1/2} \\
&+ \bar{S}_{i,k}\left(P_{i,k} - P_{i,k-1}\right)
+ g_{dir}\, g\, \rho_{i,k-1/2}\, S_{i,k-1/2}\, \Delta Z = 0,
\end{aligned}
\end{equation}

where $d$ is the donor subchannel of gap $ij$ ($i$ if $w_{ij,k}^{\ell} > 0$, $j$ if
$w_{ij,k}^{\ell} < 0$, and no term if it is zero), $\bar{S}_{i,k}$ is the flow area interpolated to
the cell center with the weight of $Pe = 0.5$, and $K_{i,k} = f_w \Delta Z / Dhy_{i,k-1/2} + k_i$
with the form loss $k_i$ taken from the upstream node for the sign of $\dot{m}_{i,k}$. In the first
cell of a block, the terms in the known $\dot{m}_{i,k-1}$ go to the right-hand side. The momentum
flux $\dot{m}^2/(S\rho)$ and the friction are linearized about the iterate $\ell$. $g_{dir}$ is set
by [!param](/Problem/TriSubChannel1PhaseProblem/gravity): $+1$ for `counter_flow`, the default, in
which the flow goes up against gravity, $-1$ for `co_flow`, and $0$ for `none`. The time-derivative
term uses $\dot{m}_{i,k}$ at the downstream node for both the new and old time levels. In matrix
form,

\begin{equation}
\label{axial-momentum-dis3}
\boldsymbol{M_{pm}}(\vec{w}^{\ell}, \vec{\dot{m}}^{\ell})\,\vec{\dot{m}} + \boldsymbol{M_{pp}}\vec{P}
= \vec{b_{p}},
\end{equation}

where the matrices are calculated using the lagged values $\vec{w}^{\ell}$, $\vec{\dot{m}}^{\ell}$.
The pressure unknown of row $k$ is the inlet pressure $P_{i,k-1}$; the pressure at the top node of a
block is known (the outlet condition or the solution of the block above) and goes to
$\vec{b_{p}}$.

- Conservation of linear momentum in the lateral direction, multiplied by $S_{ij,k}\,\bar{\rho}$:

\begin{equation}
\label{lateral-momentum-dis}
\begin{aligned}
&\frac{L_{ij}\,S_{ij,k}\,\bar{\rho}}{\Delta t}\left(w_{ij,k} - w_{ij,k}^{n}\right)
+ \frac{L_{ij}\,S_{ij,k}\,\bar{\rho}}{\Delta Z}\left(\bar{U}_{ij,k}\,\hat{w}_{ij,k}
- \bar{U}_{ij,k-1}\,\hat{w}_{ij,k-1}\right)
+ \frac{1}{2} K_{ij}\left|w_{ij,k}^{\ell}\right| w_{ij,k} \\
&- S_{ij,k}^{2}\,\bar{\rho}\left(P_{i} - P_{j}\right)_{k-1/2} = 0,
\end{aligned}
\end{equation}

where $\bar{U}_{ij,k} = \frac{1}{2}\left(\frac{\dot{m}_{i,k}^{\ell}}{S_{i,k}\rho_{i,k}} +
\frac{\dot{m}_{j,k}^{\ell}}{S_{j,k}\rho_{j,k}}\right)$ is the mean axial velocity of the two
subchannels at node $k$, $\hat{w}_{ij,k} = \alpha\, w_{ij,k} + (1-\alpha)\, w_{ij,k+1}$ is the
crossflow interpolated to node $k$, and, unlike the starred quantities, $\bar{\rho}$ is not a
donor-cell value but the mean of the two subchannels' densities interpolated to the cell center.
This equation uses the weight of $Pe = 0.5$. The crossflow below the block is known. The momentum
equations take $L_{ij}$ as the pitch $p$, the center distance of a quadrilateral lattice; see
[#34535](https://github.com/idaholab/moose/issues/34535) for triangular assemblies.
In the top cell of a block, the lagged $w_{ij,k}^{\ell}$ takes the place of $w_{ij,k+1}$, so the
crossflow of the block above does not enter. A closed gap, where the pins touch and $S_{ij,k} = 0$,
has the row $w_{ij,k} = 0$. In matrix form,

\begin{equation}
\label{lateral-momentum-dis2}
\boldsymbol{M_{wp}}\vec{P} + \boldsymbol{M_{ww}}(\vec{\dot{m}}^{\ell}, \vec{w}^{\ell})\,\vec{w} = \vec{b_{w}}.
\end{equation}

- Conservation of enthalpy:

\begin{equation}
\label{enthalpy-dis}
\begin{aligned}
&\frac{\rho_{i,k}^{\ell} h_{i,k} - \rho_{i,k}^{n} h_{i,k}^{n}}{\Delta t}\,\bar{V}_{i,k}
+ \dot{m}_{i,k}h_{i,k} - \dot{m}_{i,k-1}h_{i,k-1}
+ \sum_{j} w_{ij,k}\, h_{d,k-1/2}
+ \sum_{j} w_{ij,k}'\left(h_{i} - h_{j}\right)_{k-1/2} \\
&= \left\langle q' \right\rangle_{i,k} \Delta Z
- \sum_{j} \left(\frac{k}{c_p}\right)_{ij} \frac{S_{ij,k}\, \eta_{ij}}{L_{ij}} \left(h_{i} - h_{j}\right)_{k-1/2}
+ \left(\frac{k}{c_p}\,S\right)_{i,k+1/2} \frac{h_{i,k+1} - h_{i,k}}{\Delta Z_{k+1}}
- \left(\frac{k}{c_p}\,S\right)_{i,k-1/2} \frac{h_{i,k} - h_{i,k-1}}{\Delta Z_{k}},
\end{aligned}
\end{equation}

where $\bar{V}_{i,k} = \bar{S}_{i,k}\,\Delta Z$ with $\bar{S}_{i,k}$ as in [axial-momentum-dis], $d$
is the donor subchannel, and $\dot{m}$, $w$, and $w'$ are those of the latest flow solve. The terms
of [enthalpy-dis] are centered as follows:

- Storage/Time derivative: the outlet-face density and enthalpy and the exact cell volume $\bar{V}_{i,k}$,
  independent of $\alpha$. With the `upwind` weight the storage would act on the inlet node, which
  leaves the outlet enthalpy without a storage coefficient and makes the matrix singular as the
  time step goes to zero.
- Axial advection: the enthalpies at the inlet and outlet nodes, independent of $\alpha$.
- Diversion crossflow: the donor enthalpy at the cell center, with the weight of the donor,
  $h_{d,k-1/2} = \alpha_d\, h_{d,k-1} + (1 - \alpha_d)\, h_{d,k}$. The sweep flow of the peripheral
  subchannels with wire-wrapped pins, triangular assembly only, brings in the cell-center enthalpy
  of the sweep donor subchannel and carries out that of the subchannel itself.
- Turbulent mixing, a radial exchange through the gap: the difference of the cell-center
  enthalpies of the two subchannels, $(h_i - h_j)_{k-1/2}$, each interpolated with the weight of
  its own subchannel.
- Radial conduction, triangular assembly only: the difference of the cell-center enthalpies, the
  harmonic mean of $k/c_p$ at the cell centers of the two subchannels, the shape factor
  $\eta_{ij} = 0.66\,(p/D)\,(g_{ij}/D)^{-0.3}$, and the distance $L_{ij}$ between the subchannel
  centers.
- Axial conduction, triangular assembly only: the fluxes between adjacent nodes, with $k/c_p$ and
  $S$ interpolated to the cell centers (see the axial heat conduction above). The top cell of a
  block has no upper flux, so that face is adiabatic.
- Pin heat:
  $\left\langle q' \right\rangle_{i,k} \Delta Z = \sum_{pins} \phi_i\,\frac{1}{2}\left(q'_{k-1} + q'_{k}\right)\Delta Z$
  over the pins that touch subchannel $i$, inside the heated length only, where $q'$ is the pin
  linear heat rate and $\phi_i$ the fraction of the pin perimeter facing the subchannel: $1/4$ in a
  quadrilateral assembly, and $1/6$ for center and corner and $1/4$ for edge subchannels in a
  triangular assembly.
- Duct heat, triangular assembly only: the trapezoidal average of the duct heat flux at the inlet
  and outlet nodes, on the edge and corner subchannels.

With `upwind` the lateral terms use only the inlet enthalpies, which are known from the cell below;
with `downwind` only the outlet enthalpies, which are the unknowns of the row.

!alert note
Each subchannel interpolates $h$ and $k/c_p$ with its own weight in every lateral term, so what a
lateral term removes from one subchannel enters the other.

In matrix form,

\begin{equation}
\label{enthalpy-dis2}
 \boldsymbol{M_{hh}}(\vec{\dot{m}}, \vec{w}) \vec{h} = \vec{b_h}.
\end{equation}

The axial-sweep segregated algorithm evaluates the same balances cell by cell from lagged values: its
axial momentum equation gives the cell pressure drop with the inlet flow area and evaluates the
friction at the cell center, and its crossflow residual uses the inlet-node values of each cell.

### Energy balance id=energy_balance

!! Intentional comment to provide extra spacing

The heat added by the pins and the duct leaves the assembly through two paths:

\begin{equation}
\label{energy-balance}
\underbrace{Q_{pins} + Q_{duct}}_\text{heat added}
= \underbrace{\sum_{i} \dot{m}_i(out)\,h_i(out) - \sum_{i} \dot{m}_i(in)\,h_i(in)}_\text{enthalpy flow rate rise}
+ \underbrace{\sum_{i} \left(\frac{k}{c_p}\right)_{i} S_{i} \frac{h_i(1) - h_i(0)}{\Delta z_1}}_\text{axial conduction out of the inlet}
\end{equation}

The first term on the right is the enthalpy the flow carries out of the outlet, computed by
[SCMTHPowerPostprocessor.md]. The second is the axial conduction term of [enthalpy-dis] evaluated at
the inlet face, computed by [SCMInletConductionHeatRatePostprocessor.md]. Both are needed to close
the balance, and only the triangular assembly assembles axial conduction, so the conduction term is
zero for a quadrilateral assembly.

The inlet enthalpy is a boundary condition, prescribed with the inlet temperature. Where the
first axial cell is heated, heat conducts out of the domain through the inlet face. The outlet face
is adiabatic.

## Algorithm

!! Intentional comment to provide extra spacing

The domain can be divided into axial blocks, which are solved sequentially from the assembly inlet
to the outlet. The mass flow at the outlet of the previous block and the pressure at the inlet of
the next block provide the boundary conditions of each block. The implicit algorithms need more than
one axial cell per block. [QuadSubChannel1PhaseProblem.md] and [TriSubChannel1PhaseProblem.md] offer
three algorithms [!cite](kyriakopoulos2026numerical) for the flow equations of a block, listed in
[scm-algorithms]. There should be no appreciable differences between their results when the time and
space discretization is converged.

!table id=scm-algorithms caption=Algorithms for the flow equations of a block.
| Algorithm | [!param](/Problem/TriSubChannel1PhaseProblem/implicit) | [!param](/Problem/TriSubChannel1PhaseProblem/segregated) | Crossflow $w_{ij}$ | Mass flow $\dot{m}$ and pressure $P$ |
| - | - | - | - | - |
| [Axial-sweep segregated](#segregated) | `false` | `true` | PETSc SNES (JFNK), matrix-free, no preconditioner, on the residual [lateral1] | Marched cell by cell inside the crossflow residual function: $\dot{m}$ from the block inlet up, $P$ from the block outlet down |
| [Implicit-Segregated](#segregated) | `true` | `true` | PETSc SNES (JFNK), matrix-free, no preconditioner, on the residual [lateral1] | Each solved as a linear system with a PETSc Krylov solver and a Jacobi preconditioner, nested inside the crossflow residual function; the pressure drop is evaluated from the axial momentum system |
| [Monolithic](#monolithic) | `true` | `false` | Solved together with $\dot{m}$ and $P$ as one linear system per block, PETSc FGMRES with [!param](/Problem/TriSubChannel1PhaseProblem/monolithic_preconditioner) | Solved together with $w_{ij}$ |

In all three algorithms the enthalpy is solved separately, after the flow solve of a block.

Each PETSc solver of SCM reads its PETSc options under its own prefix; the solvers of each
algorithm, their defaults, and their prefixes are listed in
[PETSc options of the SCM solvers](petsc_options.md).

!media media_scripts/scm_solver_flowchart.py
    style=width:60%;margin-bottom:2%;margin:auto;
    id=scm-solver-flowchart
    caption=SCM solver iteration scheme

For each outer pressure iteration, blocks are visited sequentially from the assembly inlet to the
outlet. Within a block, SCM first refreshes the flow solution and then solves the enthalpy equation,
recovers temperature from pressure and enthalpy, and updates density and viscosity. The
`enthalpy_subcycles` parameter controls how many enthalpy, temperature, and property updates are
performed before the next flow solve. Its default value of one preserves the original
flow-then-enthalpy ordering. Values greater than one opt into thermal subcycling with a lagged flow
field.

The enthalpy update of the inner iteration can be relaxed:

\begin{equation}
\vec{h}^{\,\ell+1} =
\vec{h}^{\,\ell} +
\alpha_h\left[\vec{h}^{\,*}-\vec{h}^{\,\ell}\right],
\end{equation}

where $\vec{h}^{\,*}$ is the solution of the enthalpy equation, $\alpha_h$ is set by
[!param](/Problem/TriSubChannel1PhaseProblem/h_relaxation) and defaults to one. The temperature is
recovered from the relaxed enthalpy, $\vec{T}^{\,\ell+1} = \vec{T}(\vec{p},\vec{h}^{\,\ell+1})$, so
that temperature and enthalpy stay consistent. The relaxed temperature change is scaled by
$1/\alpha_h$ in the temperature convergence measure,

\begin{equation}
\epsilon_T =
\frac{\left\|\vec{T}^{\,\ell+1}-\vec{T}^{\,\ell}\right\|_2}
{\alpha_h\left(\left\|\vec{T}^{\,\ell}\right\|_2 + 10^{-14}\right)},
\end{equation}

so that it approximates the unrelaxed temperature change and changing `h_relaxation` does not
redefine `T_tol`.

After all blocks have been processed, SCM checks pressure convergence. The segregated algorithms
use the relative field change

\begin{equation}
\epsilon_P =
\frac{\left\|\vec{P}^{\,\ell+1}-\vec{P}^{\,\ell}\right\|_2}
{\left\|\vec{P}^{\,\ell}+P_{\mathrm{out}}\mathbf{1}\right\|_2+10^{-14}},
\end{equation}

whereas the monolithic algorithm uses the largest unrelaxed pressure fixed-point update among the
blocks,

\begin{equation}
\epsilon_P = \max_{\text{blocks}}
\frac{\left\|\vec{P}^{\,\star}-\vec{P}^{\,\ell}\right\|_2}
{\left\|\vec{P}^{\,\ell}+P_{\mathrm{out}}\mathbf{1}\right\|_2+10^{-14}},
\end{equation}

where $\vec{P}^{\,\star}$ is the pressure of the monolithic linear solve of the block, over its
nodes $k-1$ of each cell. Measuring the monolithic update before post-solve relaxation keeps the
meaning of [!param](/Problem/TriSubChannel1PhaseProblem/P_tol) independent of
[!param](/Problem/TriSubChannel1PhaseProblem/pressure_relaxation). If the pressure field has not
converged, the block sweep starts again at the inlet; pressure information therefore requires
multiple outer iterations to propagate upstream when several blocks are used.
[!param](/Problem/TriSubChannel1PhaseProblem/P_maxit) and
[!param](/Problem/TriSubChannel1PhaseProblem/T_maxit) limit the outer and thermal iterations,
respectively. `P_maxit = 0` selects an automatic outer-iteration limit: 20 times the number of
blocks for the segregated algorithms, five for a single block, and 100 for the monolithic algorithm.

### Segregated algorithms id=segregated

!! Intentional comment to provide extra spacing

The segregated algorithms solve the crossflow of a block as the root of a combined residual function
based on the lateral momentum equation,

\begin{equation}
\label{lateral1}
f(w_{ij}) = \frac{dw_{ij}}{dt} L_{ij} + \frac{L_{ij} }{\Delta z} \Delta (w_{ij} \bar{U })  - S_{ij} \Delta P_{ij} + \frac{1}{2} K_{ij}
\frac{w_{ij}|w_{ij}|}{\bar{\rho}}= 0,
\end{equation}

with the Jacobian-free Newton-Krylov method of the nonlinear equation solver (SNES) of the Portable,
Extensible Toolkit for Scientific Computation [PETSc](https://petsc.org/release/), without a
preconditioner. The main unknown of this nonlinear residual is the crossflow $w_{ij}$. Each time the
Newton solver evaluates $f(w_{ij})$, the residual function first updates the other flow variables,
such as the mass flow $\dot{m}_i$, the turbulent crossflow $w'_{ij}$, the pressure drop
$\Delta P_i$, and the pressure $P_i$, from the current $w_{ij}$, so all flow variables of the block
are solved for at the same time. $P_i$ is the local pressure minus the exit pressure,
$P_i (z) - P_{exit}$, so at the exit $P_{i}$ is zero. [lateral1] is the residual of the
axial-sweep segregated algorithm; the implicit-segregated algorithm evaluates it as the residual of
[lateral-momentum-dis2] at the current crossflow. The two segregated algorithms differ in how they
update $\dot{m}$ and $P$ inside the residual function.

#### Axial-sweep segregated

!! Intentional comment to provide extra spacing

This is the default algorithm, selected with `implicit = false` and historically called explicit-segregated, where the unknown flow variables are calculated directly through their governing equations by an axial sweep. The variables are updated sequentially from block inlet to block outlet except for pressure which is updated from block outlet to block inlet. Blocks are solved sequentially from assembly inlet to assembly outlet. The sweep runs cell by cell inside the crossflow residual function, rather than solving a system for the block; in time the algorithm is backward Euler, as are the others. Of the stabilization
methods, only the enthalpy relaxation [!param](/Problem/TriSubChannel1PhaseProblem/h_relaxation) applies; the crossflow damping
and the equation and solution relaxations described under [#monolithic] are specific to the
monolithic algorithm.

The explicit solver discretizes the equations as the implicit solver does and honors [!param](/Problem/TriSubChannel1PhaseProblem/interpolation_scheme) and [!param](/Problem/TriSubChannel1PhaseProblem/enthalpy_interpolation_scheme). Each cell-center term takes the inlet part, weighted by $\alpha$, from the node below and the outlet part, weighted by $1 - \alpha$, from the outlet node of the current iterate; in the enthalpy equation the outlet coefficients of the subchannel being updated are kept on the left-hand side. With `upwind` the cell-center values are the inlet values, which the sweep has already computed, so each cell follows from the one below as in the traditional marching method. Weights that put part of the cell-center values on the outlet node make the sweep partially implicit. In the enthalpy equation the outlet enthalpy of the subchannel being updated is solved for directly, while the outlet enthalpies of the other subchannels are those of the current iterate, updated as a Gauss-Seidel sweep over the subchannels and converged by the outer temperature iterations. In the flow equations the outlet values are those of the current iterate, and the crossflow solve, which runs the sweep inside its residual function, converges them. With these weights, the outer temperature iterations and the crossflow solve may need more iterations than with `upwind`, and a solve that does not converge with `upwind` may still not converge.

#### Implicit-Segregated

!! Intentional comment to provide extra spacing

In this case, the governing mass, axial momentum and crossflow momentum equations are recast in matrix form and the flow variables are calculated by solving the corresponding system. This means that variables are solved for concurrently for the whole block. Inside the crossflow residual function, the mass flow [mass-dis] and the pressure are each solved as a linear system with a PETSc Krylov solver and a Jacobi preconditioner, and the cell pressure drop is evaluated from the axial momentum system [axial-momentum-dis3] at the current mass flow. Otherwise, the solution algorithm is the same as in the default axial-sweep algorithm, including which
stabilization methods apply.

### Monolithic algorithm id=monolithic

!! Intentional comment to provide extra spacing

In this case, the governing mass, axial momentum and crossflow momentum  conservation equations are recast in matrix form and combined into a single system. The system of all the subchannel equations looks like this:

\begin{equation}
\begin{bmatrix}
\boldsymbol{M_{mm}} & \boldsymbol{M_{mp}} & \boldsymbol{M_{mw}} & 0\\
\boldsymbol{M_{pm}} & \boldsymbol{M_{pp}} & 0 & 0 \\
0 & \boldsymbol{M_{wp}} & \boldsymbol{M_{ww}} & 0 \\
0 & 0 & 0 & \boldsymbol{M_{hh}}
\end{bmatrix}
\times
\begin{bmatrix}
\vec{\dot{m}} \\
\vec{P} \\
\vec{w}\\
\vec{h}
\end{bmatrix} =
\begin{bmatrix}
\vec{b}_m\\
\vec{b_p} \\
\vec{b_w} \\
\vec{b_h}
\end{bmatrix}
\end{equation}

The first block row is [mass-dis-monolithic], with $\boldsymbol{M_{mp}}$ defined by
[mass-pressure-block] and $\vec{b}_m$ defined by [mass-rhs]. Since the enthalpy governing equations
are uncoupled from the other equations in this otherwise monolithic system (enthalpy is coupled to
the flow equations through the fluid-property update), enthalpy is lagged and solved separately.
The flow system retrieves $\vec{\dot{m}}$, $\vec{P}$, and $\vec{w}$ concurrently at every node in a
block; $\vec{\Delta P}$ is not explicitly calculated. The monolithic flow system is solved with PETSc
FGMRES and the preconditioner set by
[!param](/Problem/TriSubChannel1PhaseProblem/monolithic_preconditioner):

- `fieldsplit_ilu`, the default, and `fieldsplit_lu` use a multiplicative field split with one
  split per field, whose diagonal block is factored with ILU(0) or exactly. The split omits the
  blocks above the diagonal, so it is a block Gauss-Seidel preconditioner rather than an exact
  inverse;
- `lu` factors the monolithic matrix exactly with MUMPS.

The preconditioner of each block is kept across monolithic solves and time steps and
preconditions the following solves, since the matrix changes little between them. It is rebuilt
when a solve needs more than
[!param](/Problem/TriSubChannel1PhaseProblem/monolithic_refactor_iterations) FGMRES iterations,
after a retry, and when a time step is rejected. The default of 10 suits the exact
factorization, which needs a few iterations while it stays accurate; the field splits need more,
so they are rebuilt for every solve unless the threshold is raised.

The exact factorization is never retried, but its cost grows faster than the system size. The
tolerances are [!param](/Problem/TriSubChannel1PhaseProblem/rtol) and
[!param](/Problem/TriSubChannel1PhaseProblem/atol), both $10^{-6}$ by default, and
[!param](/Problem/TriSubChannel1PhaseProblem/maxit), $10^4$ by default. The FGMRES restart length is
set by [!param](/Problem/TriSubChannel1PhaseProblem/monolithic_gmres_restart), and other PETSc
options of the monolithic solve can be passed with the `-scm_monolithic_` prefix; see
[Troubleshooting failed solves](user_notes.md#troubleshooting) for choosing them. SCM checks the
PETSc convergence reason for both the monolithic flow and enthalpy linear solves and reports the
reason, iteration count, and residual norm instead of accepting a diverged solution.

The monolithic system does not couple all fields implicitly. The axial momentum equation sees the crossflow only through its
lagged coefficients, so $\boldsymbol{M_{pw}} = 0$, and the lateral momentum equation sees the mass
flow only through its lagged coefficients, so $\boldsymbol{M_{wm}} = 0$. Each temperature iteration
of a block performs one monolithic solve, which is one Picard step on these coefficients:

1. The turbulent crossflow $w'_{ij}$ is evaluated from the current mass flow with
   [mixing-mass-flux], and the three flow equations are assembled about the current iterate $\ell$:
   [mass-dis-monolithic], [axial-momentum-dis3], and [lateral-momentum-dis2].
2. The crossflow damping and the equation relaxation are applied, and the system is solved.
3. The pressure error is measured, the post-solve relaxation is applied, and $\vec{\dot{m}}$,
   $\vec{P}$, $\vec{w}$, and the net crossflow are stored. $w'_{ij}$ is reevaluated from the new
   mass flow.
4. The enthalpy, temperature, density, and viscosity of the block are updated.

The outer iteration stops when the largest unrelaxed pressure update of the blocks falls below
[!param](/Problem/TriSubChannel1PhaseProblem/P_tol) and every block has met [!param](/Problem/TriSubChannel1PhaseProblem/T_tol) in that iteration. The
crossflow is not tested separately. An iteration limit that is reached marks the solve as not
converged; it is not an error.

Before the monolithic system is solved, SCM adds a damping term to the crossflow equation, unless it
is turned off, and then applies the optional equation and solution relaxation described below. These
steps stabilize the iteration on the coupled $\dot{\mathbf m}$, $\mathbf P$, and $\mathbf W$ fields
of the monolithic system, where $\mathbf W$ is the vector of crossflows $w_{ij}$. They do not change
the converged solution but can add outer iterations. They apply to the monolithic algorithm only;
the enthalpy relaxation [!param](/Problem/TriSubChannel1PhaseProblem/h_relaxation) described
above applies to all algorithms.

#### 1. Crossflow damping

!! Intentional comment to provide extra spacing

The damping, controlled by
[!param](/Problem/TriSubChannel1PhaseProblem/crossflow_pseudo_time_damping) and on by default, adds a
pseudo-time derivative to the crossflow equation, which makes each monolithic solve a step of
pseudo-transient continuation [!cite](kelley1998convergence) in the crossflow:

\begin{equation}
M_{wp}\,\mathbf P^{\ell+1} + M_{ww}\,\mathbf W^{\ell+1} +
\mathbf{added\_K}^{\ell}\left(\mathbf W^{\ell+1}-\mathbf W^{\ell}\right) = \mathbf b_w,
\qquad
\mathrm{added\_K}_{ij}^{\ell} = \frac{m_{ij}}{\Delta\tau^{\ell}},
\qquad
m_{ij} = L_{ij}\,S_{ij}\,\bar{\rho},
\end{equation}

i.e. the diagonal matrix $\mathbf{added\_K}^{\ell}$ is added to $M_{ww}$ and
$\mathbf{added\_K}^{\ell}\,\mathbf W^{\ell}$ to $\mathbf b_w$. $m_{ij}$ is the crossflow inertia of
gap $ij$, the coefficient of the time derivative in [lateral-momentum-dis], with $L_{ij}$, $S_{ij}$,
and $\bar{\rho}$ as defined there, and $\Delta\tau^{\ell}$ is the pseudo-time step of monolithic solve
$\ell$, one per temperature iteration of the block. The damping thus acts as an added crossflow resistance on the scale of the transient term,
and improves the conditioning of the monolithic system. Its two parts play different roles:

- +The right-hand-side compensation+ $\mathbf{added\_K}^{\ell}\,\mathbf W^{\ell}$ makes the converged
  solution independent of the damping, since the term vanishes at $\mathbf W^{\ell+1}=\mathbf W^{\ell}$.
  Without it, the added resistance remains at convergence and pulls the crossflow toward zero, with
  an error that grows with axial refinement.
- +The growth of the pseudo-time step+ recovers the convergence rate of the undamped system: a small
  step keeps the solves well conditioned far from the solution but slows the outer iteration near
  it.

A decaying damping without the compensation biases the solution wherever it has not vanished when
the outer iteration stops; a fixed damping with it converges slowly. The pseudo-time step uses a
switched evolution relaxation [!cite](mulder1985experiments),

\begin{equation}
\Delta\tau^{\ell} = \max\left(\Delta\tau_0,\;\Delta\tau_0\,
\frac{\left\|\mathbf r_w^{0}\right\|_2}{\left\|\mathbf r_w^{\ell}\right\|_2}\,\frac{1}{\gamma}\right),
\qquad
\mathbf r_w^{\ell} = M_{wp}\,\mathbf P^{\ell} + M_{ww}\,\mathbf W^{\ell} - \mathbf b_w,
\end{equation}

where $\Delta\tau_0$ is set by
[!param](/Problem/TriSubChannel1PhaseProblem/crossflow_pseudo_time_step), $\mathbf r_w^{\ell}$ is the
crossflow residual at the current iterate before the damping is added, and the reference
$\left\|\mathbf r_w^{0}\right\|_2$ is the largest residual norm of the block in the current solve so
far, rather than the first, which can be zero up to round-off for a uniform initial state. The step
grows without bound as the residual falls, so the damping vanishes at convergence. The monolithic
linear solve starts from the current iterate, and its tolerance
[!param](/Problem/TriSubChannel1PhaseProblem/rtol) applies to the residual of that iterate.

As the step grows, the system can become too poorly conditioned for a field-split preconditioner.
Each monolithic solve is therefore attempted with at most
[!param](/Problem/TriSubChannel1PhaseProblem/monolithic_retry_maxit) Krylov iterations, 1000 by
default, and retried from the same iterate if it does not converge: for retry $r = 1, \ldots, 8$,

\begin{equation}
\frac{1}{\Delta\tau^{\ell,r}} = \frac{1}{\Delta\tau^{\ell,r-1}} + \delta_r,
\qquad
\delta_r = \max\left(\frac{1}{\Delta\tau^{\ell,r-1}},\;\frac{0.05}{\Delta\tau_0}\right),
\qquad
\Delta\tau^{\ell,0} = \Delta\tau^{\ell},
\end{equation}

with the matching increment $\operatorname{diag}(m_{ij}\,\delta_r)$ added to $M_{ww}$ and
$\operatorname{diag}(m_{ij}\,\delta_r)\,\mathbf W^{\ell}$ to $\mathbf b_w$. The increment halves a
step up to $20\,\Delta\tau_0$ and cuts a larger one to below $20\,\Delta\tau_0$; this is the step
rejection of pseudo-transient continuation. The last attempt uses the full
[!param](/Problem/TriSubChannel1PhaseProblem/maxit), and if it fails SCM stops with an error. The
increments are added after the crossflow equation relaxation described below, so unlike the damping
of the first attempt they are not scaled by $1/\alpha_W$: after $n$ retries the damping is
$\left(1/\alpha_W + 2^n - 1\right)\mathbf{added\_K}^{\ell}$ rather than
$2^n\,\mathbf{added\_K}^{\ell}/\alpha_W$, for increments of $1/\Delta\tau$.

The step is fixed for all Krylov iterations of a monolithic solve and recomputed at the next
monolithic solve of the block, in its next temperature iteration, so it can grow between solves and
the retry increments apply only to the failed solve. Each retry also doubles the block factor
$\gamma$, which persists over the later monolithic solves of the block, capped at $2^8$. $\gamma$ and
the reference residual reset at the start of each SCM solve, that is each time step and, under a
MultiApp fixed-point iteration, each fixed-point iteration; the step then still grows as the residual
falls, from a level $\gamma$ times lower. With $\mathbf{added\_K}_0$ the damping at $\Delta\tau_0$, a solve and its retries damp
by at most $\mathbf{added\_K}_0/\alpha_W + (2^8-1)\,\mathbf{added\_K}_0$. The damped monolithic solve
is summarized in [scm-damping-flowchart].

!media media_scripts/scm_crossflow_damping_flowchart.py
    style=width:60%;margin-bottom:2%;margin:auto;
    id=scm-damping-flowchart
    caption=One damped monolithic solve of a block in the monolithic algorithm

The converged solution does not depend on $\Delta\tau_0$; only the cost and the robustness of the
iteration do. [Troubleshooting failed solves](user_notes.md#troubleshooting) gives guidance for
choosing it.

#### 2. Equation under-relaxation

!! Intentional comment to provide extra spacing

Classical linear under-relaxation is applied separately to each equation
$f\in\{\mathbf m,\mathbf p,\mathbf W\}$. The factors are user-selectable through
[!param](/Problem/TriSubChannel1PhaseProblem/mass_flow_equation_relaxation), [!param](/Problem/TriSubChannel1PhaseProblem/pressure_equation_relaxation), and
[!param](/Problem/TriSubChannel1PhaseProblem/crossflow_equation_relaxation); their defaults are
\begin{equation}
\alpha_m=1.0,\qquad \alpha_p=1.0,\qquad \alpha_W=0.1.
\end{equation}
For each equation, with $D_f=\operatorname{diag}(M_{ff})$, only the diagonal and right-hand side
are modified:
\begin{equation}
\begin{aligned}
M_{ff} &\leftarrow M_{ff} +
\left(\frac{1}{\alpha_f}-1\right)D_f, \\
\mathbf b_f &\leftarrow \mathbf b_f +
\left(\frac{1}{\alpha_f}-1\right)D_f\,\mathbf x^{\text{old}}_f.
\end{aligned}
\end{equation}
The off-diagonal entries are unchanged. A factor of one bypasses relaxation, while a factor below
one increases the diagonal magnitude and damps the update toward the previous iterate without
changing the fixed point. With the defaults, only the crossflow equation is under-relaxed. Because
$D_W$ includes the crossflow damping added before it, $D_W = \mathbf d + \mathbf{added\_K}^{\ell}$, where
the vector $\mathbf d$ is the diagonal of $M_{ww}$ without the damping: the time, self-advection,
and friction coefficients of each gap in [lateral-momentum-dis]. The crossflow equation the monolithic
solve satisfies is therefore

\begin{equation}
\label{relaxed-crossflow}
M_{wp}\,\mathbf P + M_{ww}\,\mathbf W - \mathbf b_w =
-\left[\frac{\mathbf{added\_K}^{\ell}}{\alpha_W} + \frac{1-\alpha_W}{\alpha_W}\operatorname{diag}(\mathbf d)\right]
\left(\mathbf W - \mathbf W^{\ell}\right),
\end{equation}

the damping scaled by $1/\alpha_W$ plus the classical under-relaxation of the undamped equation. Both
terms vanish at $\mathbf W = \mathbf W^{\ell}$.

#### 3. Post-solve solution relaxation

!! Intentional comment to provide extra spacing

After the monolithic system is solved, each solution field can be relaxed independently:

\begin{equation}
\mathbf x_f^{\,\ell+1} =
\beta_f\mathbf x_f^\star + (1-\beta_f)\mathbf x_f^{\,\ell},
\end{equation}

where $\mathbf x_f^\star$ is the raw linear solution. The factors are set with
[!param](/Problem/TriSubChannel1PhaseProblem/mass_flow_relaxation), [!param](/Problem/TriSubChannel1PhaseProblem/pressure_relaxation), and [!param](/Problem/TriSubChannel1PhaseProblem/crossflow_relaxation); all three default to
one. Equation relaxation and post-solve relaxation are independent and may be used together. Both
preserve the fixed point: equation relaxation modifies the matrix and right-hand side before the
linear solve, while post-solve relaxation damps the fixed-point update after that solve.

#### 4. Net effect

!! Intentional comment to provide extra spacing

Crossflow damping and equation relaxation both increase the crossflow diagonal, but neither
guarantees strict diagonal dominance for every geometry and flow state; post-solve relaxation does
not change the conditioning. All three preserve the fixed point, so the converged solution does not
depend on them, up to the outer-iteration tolerance [!param](/Problem/TriSubChannel1PhaseProblem/P_tol).
