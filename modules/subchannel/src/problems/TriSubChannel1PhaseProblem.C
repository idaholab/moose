//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TriSubChannel1PhaseProblem.h"
#include "AuxiliarySystem.h"
#include "TriSubChannelMesh.h"
#include "SubChannel1PhaseProblem.h"
#include "SinglePhaseFluidProperties.h"
#include "SCM.h"
#include <limits> // for std::numeric_limits
#include <cmath>  // for std::isnan
#include <unordered_map>
#include "SCMMixingClosureBase.h"

registerMooseObject("SubChannelApp", TriSubChannel1PhaseProblem);

InputParameters
TriSubChannel1PhaseProblem::validParams()
{
  InputParameters params = SubChannel1PhaseProblem::validParams();
  params.addClassDescription("Solver class for subchannels in a triangular lattice assembly and "
                             "bare/wire-wrapped fuel pins");
  return params;
}

TriSubChannel1PhaseProblem::TriSubChannel1PhaseProblem(const InputParameters & params)
  : SubChannel1PhaseProblem(params),
    _tri_sch_mesh(SCM::getMesh<TriSubChannelMesh>(_subchannel_mesh))
{
  createTriSolverStorage();
}

TriSubChannel1PhaseProblem::~TriSubChannel1PhaseProblem()
{
  PetscErrorCode ierr = cleanUp();
  if (ierr)
    mooseError(name(), ": Error in memory cleanup");
}

void
TriSubChannel1PhaseProblem::createTriSolverStorage()
{
  // Initializing heat conduction system
  LibmeshPetscCall(createPetscMatrix(
      _hc_axial_heat_conduction_mat, _block_size * _n_channels, _block_size * _n_channels));
  LibmeshPetscCall(createPetscVector(_hc_axial_heat_conduction_rhs, _block_size * _n_channels));
  LibmeshPetscCall(createPetscMatrix(
      _hc_radial_heat_conduction_mat, _block_size * _n_channels, _block_size * _n_channels));
  LibmeshPetscCall(createPetscVector(_hc_radial_heat_conduction_rhs, _block_size * _n_channels));
  LibmeshPetscCall(createPetscMatrix(
      _hc_sweep_enthalpy_mat, _block_size * _n_channels, _block_size * _n_channels));
  LibmeshPetscCall(createPetscVector(_hc_sweep_enthalpy_rhs, _block_size * _n_channels));
}

void
TriSubChannel1PhaseProblem::resizeSolverStorage()
{
  SubChannel1PhaseProblem::resizeSolverStorage();
  LibmeshPetscCall(cleanUp());
  createTriSolverStorage();
}

PetscErrorCode
TriSubChannel1PhaseProblem::cleanUp()
{
  PetscFunctionBegin;
  // Clean up heat conduction system
  LibmeshPetscCall(MatDestroy(&_hc_axial_heat_conduction_mat));
  LibmeshPetscCall(VecDestroy(&_hc_axial_heat_conduction_rhs));
  LibmeshPetscCall(MatDestroy(&_hc_radial_heat_conduction_mat));
  LibmeshPetscCall(VecDestroy(&_hc_radial_heat_conduction_rhs));
  LibmeshPetscCall(MatDestroy(&_hc_sweep_enthalpy_mat));
  LibmeshPetscCall(VecDestroy(&_hc_sweep_enthalpy_rhs));
  PetscFunctionReturn(LIBMESH_PETSC_SUCCESS);
}

void
TriSubChannel1PhaseProblem::initializeSolution()
{
  detectDeformation();

  if (_deformation)
  {
    // update surface area, wetted perimeter based on: Dpin, displacement
    Real standard_area, wire_area, additional_area, wetted_perimeter, displaced_area;
    auto flat_to_flat = _tri_sch_mesh.getFlatToFlat(_scm_assembly);
    auto n_rings = _tri_sch_mesh.getNumOfRings(_scm_assembly);
    auto pitch = _subchannel_mesh.getPitch(_scm_assembly);
    auto pin_diameter = _subchannel_mesh.getPinDiameter(_scm_assembly);
    auto wire_diameter = _tri_sch_mesh.getWireDiameter(_scm_assembly);
    auto wire_lead_length = _tri_sch_mesh.getWireLeadLength(_scm_assembly);
    auto gap = _tri_sch_mesh.getDuctToPinGap(_scm_assembly);
    auto z_blockage = _subchannel_mesh.getZBlockage(_scm_assembly);
    auto index_blockage = _subchannel_mesh.getIndexBlockage(_scm_assembly);
    auto reduction_blockage = _subchannel_mesh.getReductionBlockage(_scm_assembly);
    auto theta =
        std::acos(wire_lead_length /
                  std::sqrt(Utility::pow<2>(wire_lead_length) +
                            Utility::pow<2>(libMesh::pi * (pin_diameter + wire_diameter))));
    for (const auto iz : make_range(_n_cells + 1))
    {
      for (const auto i_ch : make_range(_n_channels))
      {
        auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
        auto * node = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto Z = _z_grid[iz];
        Real rod_area = 0.0;
        Real rod_perimeter = 0.0;
        for (auto i_pin : _subchannel_mesh.getChannelPins(i_ch, _scm_assembly))
        {
          auto * pin_node = _subchannel_mesh.getPinNode(i_pin, iz, _scm_assembly);
          if (subch_type == EChannelType::CENTER || subch_type == EChannelType::CORNER)
          {
            rod_area +=
                (1.0 / 6.0) * 0.25 * M_PI * (*_Dpin_soln)(pin_node) * (*_Dpin_soln)(pin_node);
            rod_perimeter += (1.0 / 6.0) * M_PI * (*_Dpin_soln)(pin_node);
          }
          else
          {
            rod_area +=
                (1.0 / 4.0) * 0.25 * M_PI * (*_Dpin_soln)(pin_node) * (*_Dpin_soln)(pin_node);
            rod_perimeter += (1.0 / 4.0) * M_PI * (*_Dpin_soln)(pin_node);
          }
        }

        if (subch_type == EChannelType::CENTER)
        {
          standard_area = Utility::pow<2>(pitch) * std::sqrt(3.0) / 4.0;
          additional_area = 0.0;
          displaced_area = 0.0;
          wire_area = libMesh::pi * Utility::pow<2>(wire_diameter) / 8.0 / std::cos(theta);
          wetted_perimeter = rod_perimeter + 0.5 * libMesh::pi * wire_diameter / std::cos(theta);
        }
        else if (subch_type == EChannelType::EDGE)
        {
          standard_area = pitch * (pin_diameter / 2.0 + gap);
          additional_area = 0.0;
          displaced_area = (*_displacement_soln)(node)*pitch;
          wire_area = libMesh::pi * Utility::pow<2>(wire_diameter) / 8.0 / std::cos(theta);
          wetted_perimeter =
              rod_perimeter + 0.5 * libMesh::pi * wire_diameter / std::cos(theta) + pitch;
        }
        else
        {
          standard_area = 1.0 / std::sqrt(3.0) * Utility::pow<2>(pin_diameter / 2.0 + gap);
          additional_area = 0.0;
          displaced_area = 1.0 / std::sqrt(3.0) *
                           (pin_diameter + 2.0 * gap + (*_displacement_soln)(node)) *
                           (*_displacement_soln)(node);
          wire_area = libMesh::pi / 24.0 * Utility::pow<2>(wire_diameter) / std::cos(theta);
          wetted_perimeter =
              rod_perimeter + libMesh::pi * wire_diameter / std::cos(theta) / 6.0 +
              2.0 / std::sqrt(3.0) * (pin_diameter / 2.0 + gap + (*_displacement_soln)(node));
        }

        // Calculate subchannel area
        auto subchannel_area =
            standard_area + additional_area + displaced_area - rod_area - wire_area;

        // Correct subchannel area and wetted perimeter in case of overlapping pins
        auto overlapping_pin_area = 0.0;
        auto overlapping_wetted_perimeter = 0.0;
        for (auto i_gap : _subchannel_mesh.getChannelGaps(i_ch, _scm_assembly))
        {
          auto gap_pins = _subchannel_mesh.getGapPins(i_gap, _scm_assembly);
          auto pin_1 = gap_pins.first;
          auto pin_2 = gap_pins.second;
          auto * pin_node_1 = _subchannel_mesh.getPinNode(pin_1, iz, _scm_assembly);
          auto * pin_node_2 = _subchannel_mesh.getPinNode(pin_2, iz, _scm_assembly);
          auto Diameter1 = (*_Dpin_soln)(pin_node_1);
          auto Radius1 = Diameter1 / 2.0;
          auto Diameter2 = (*_Dpin_soln)(pin_node_2);
          auto Radius2 = Diameter2 / 2.0;
          auto pitch = _subchannel_mesh.getPitch(_scm_assembly);

          if (pitch < (Radius1 + Radius2)) // overlapping pins
          {
            mooseWarning(" The gap of index : '", i_gap, " at axial cell ", iz, " ' is blocked.");
            auto cos1 =
                (pitch * pitch + Radius1 * Radius1 - Radius2 * Radius2) / (2 * pitch * Radius1);
            auto cos2 =
                (pitch * pitch + Radius2 * Radius2 - Radius1 * Radius1) / (2 * pitch * Radius2);
            auto angle1 = 2.0 * acos(cos1);
            auto angle2 = 2.0 * acos(cos2);
            // half of the intersecting arc-length
            overlapping_wetted_perimeter += 0.5 * angle1 * Radius1 + 0.5 * angle2 * Radius2;
            // Half of the overlapping area
            overlapping_pin_area +=
                0.5 * Radius1 * Radius1 * acos(cos1) + 0.5 * Radius2 * Radius2 * acos(cos2) -
                0.25 * sqrt((-pitch + Radius1 + Radius2) * (pitch + Radius1 - Radius2) *
                            (pitch - Radius1 + Radius2) * (pitch + Radius1 + Radius2));
          }
        }
        subchannel_area += overlapping_pin_area;           // correct surface area
        wetted_perimeter += -overlapping_wetted_perimeter; // correct wetted perimeter

        // Apply area reduction on subchannels affected by blockage
        auto index = 0;
        for (const auto & i_blockage : index_blockage)
        {
          if (i_ch == i_blockage && (Z >= z_blockage.front() && Z <= z_blockage.back()))
          {
            subchannel_area *= reduction_blockage[index];
          }
          index++;
        }
        _S_flow_soln->set(node, subchannel_area);
        _w_perim_soln->set(node, wetted_perimeter);
      }
    }
    // update map of gap between pins (gij) based on: Dpin, displacement
    for (const auto iz : make_range(_n_cells + 1))
    {
      for (const auto i_gap : make_range(_n_gaps))
      {
        auto gap_pins = _subchannel_mesh.getGapPins(i_gap, _scm_assembly);
        auto pin_1 = gap_pins.first;
        auto pin_2 = gap_pins.second;
        auto * pin_node_1 = _subchannel_mesh.getPinNode(pin_1, iz, _scm_assembly);
        auto * pin_node_2 = _subchannel_mesh.getPinNode(pin_2, iz, _scm_assembly);

        if (pin_1 == pin_2) // Corner or edge gap
        {
          auto displacement = 0.0;
          auto counter = 0.0;
          for (auto i_ch : _subchannel_mesh.getPinChannels(pin_1, _scm_assembly))
          {
            auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
            auto * node = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
            if (subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER)
            {
              displacement += (*_displacement_soln)(node);
              counter += 1.0;
            }
          }
          displacement = displacement / counter;
          _tri_sch_mesh.setGapWidth(iz,
                                    i_gap,
                                    0.5 * (flat_to_flat - (n_rings - 1) * pitch * std::sqrt(3.0) -
                                           (*_Dpin_soln)(pin_node_1)) +
                                        displacement,
                                    _scm_assembly);
        }
        else // center gap
        {
          _tri_sch_mesh.setGapWidth(iz,
                                    i_gap,
                                    pitch - (*_Dpin_soln)(pin_node_1) / 2.0 -
                                        (*_Dpin_soln)(pin_node_2) / 2.0,
                                    _scm_assembly);
        }
        // if pins come in contact, the gap is zero
        if (_tri_sch_mesh.getGapWidth(iz, i_gap, _scm_assembly) <= 0.0)
          _tri_sch_mesh.setGapWidth(iz, i_gap, 0.0, _scm_assembly);
      }
    }
  }

  for (const auto iz : make_range(1u, _n_cells + 1))
  {
    for (const auto i_ch : make_range(_n_channels))
    {
      auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
      auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
      _mdot_soln->set(node_out, (*_mdot_soln)(node_in));
    }
  }

  // We must do a global assembly to make sure data is parallel consistent before we do things
  // like compute L2 norms
  _aux->solution().close();
}

Real
TriSubChannel1PhaseProblem::computeAddedHeatPin(unsigned int i_ch,
                                                unsigned int iz,
                                                unsigned int assembly) const
{
  const auto & z_grid = _subchannel_mesh.getZGrid(assembly);
  if (!_pin_mesh_exist)
    return 0.0;

  // Compute axial location of nodes.
  auto z2 = z_grid[iz];
  auto z1 = z_grid[iz - 1];
  auto heated_length = _subchannel_mesh.getHeatedLength(assembly);
  auto unheated_length_entry = _subchannel_mesh.getHeatedLengthEntry(assembly);
  if (MooseUtils::absoluteFuzzyGreaterThan(z2, unheated_length_entry) &&
      MooseUtils::absoluteFuzzyLessThan(z1, unheated_length_entry + heated_length))
  {
    // Compute the height of this element.
    auto dz = z2 - z1;
    Real factor;
    auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, assembly);
    switch (subch_type)
    {
      case EChannelType::CENTER:
        factor = 1.0 / 6.0;
        break;
      case EChannelType::EDGE:
        factor = 1.0 / 4.0;
        break;
      case EChannelType::CORNER:
        factor = 1.0 / 6.0;
        break;
      default:
        return 0.0; // handle invalid subch_type if needed
    }
    double heat_rate_in = 0.0;
    double heat_rate_out = 0.0;
    for (auto i_pin : _subchannel_mesh.getChannelPins(i_ch, assembly))
    {
      auto * node_in = _subchannel_mesh.getPinNode(i_pin, iz - 1, assembly);
      auto * node_out = _subchannel_mesh.getPinNode(i_pin, iz, assembly);
      heat_rate_out += factor * (*_q_prime_soln)(node_out);
      heat_rate_in += factor * (*_q_prime_soln)(node_in);
    }
    return (heat_rate_in + heat_rate_out) * dz / 2.0;
  }
  else
    return 0.0;
}

Real
TriSubChannel1PhaseProblem::getSubChannelPeripheralDuctWidth(unsigned int i_ch,
                                                             unsigned int assembly) const
{
  auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, assembly);
  if (subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER)
  {
    auto width = _subchannel_mesh.getPitch(assembly);
    if (subch_type == EChannelType::CORNER)
      width = 2.0 / std::sqrt(3.0) *
              (_subchannel_mesh.getPinDiameter(assembly) / 2.0 +
               _tri_sch_mesh.getDuctToPinGap(assembly));
    return width;
  }
  else
    mooseError("Channel is not a perimetric subchannel ");
}

Real
TriSubChannel1PhaseProblem::computeConductionDiffusivity(const Node * node) const
{
  const auto P = (*_P_soln)(node) + getOutletPressure();
  const auto T = (*_T_soln)(node);
  return _fp->k_from_p_T(P, T) / _fp->cp_from_p_T(P, T);
}

void
TriSubChannel1PhaseProblem::solveh(int iblock)
{
  unsigned int last_node = (iblock + 1) * _block_size;
  unsigned int first_node = iblock * _block_size + 1;
  const Real & wire_lead_length = _tri_sch_mesh.getWireLeadLength(_scm_assembly);
  const Real & wire_diameter = _tri_sch_mesh.getWireDiameter(_scm_assembly);
  const Real & pitch = _subchannel_mesh.getPitch(_scm_assembly);
  const Real & pin_diameter = _subchannel_mesh.getPinDiameter(_scm_assembly);

  if (iblock == 0)
  {
    for (const auto i_ch : make_range(_n_channels))
    {
      auto * node = _subchannel_mesh.getChannelNode(i_ch, 0, _scm_assembly);
      auto h_out = _fp->h_from_p_T((*_P_soln)(node) + getOutletPressure(), (*_T_soln)(node));
      if (h_out < 0)
      {
        mooseError(
            name(), " : Calculation of negative Enthalpy h_out = : ", h_out, " Axial Level= : ", 0);
      }
      _h_soln->set(node, h_out);
    }
  }

  if (!_implicit_bool)
  {
    for (const auto iz : make_range(first_node, last_node + 1))
    {
      auto z_grid = _subchannel_mesh.getZGrid(_scm_assembly);
      auto dz = z_grid[iz] - z_grid[iz - 1];
      // Calculation of average mass flux of all periphery subchannels
      Real edge_flux_ave = 0.0;
      Real mdot_sum = 0.0;
      Real si_sum = 0.0;
      for (const auto i_ch : make_range(_n_channels))
      {
        auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
        if (subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER)
        {
          auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
          auto Si = (*_S_flow_soln)(node_in);
          auto mdot_in = (*_mdot_soln)(node_in);
          mdot_sum = mdot_sum + mdot_in;
          si_sum = si_sum + Si;
        }
      }
      edge_flux_ave = mdot_sum / si_sum;

      // Cell-center interpolation weight and conduction diffusivity k / cp of every channel.
      // Radial conduction through a gap needs both for the two channels of the gap
      std::vector<PetscScalar> alpha_ch(_n_channels);
      std::vector<Real> diff_c(_n_channels);
      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
        auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        alpha_ch[i_ch] = computeEnthalpyInterpolationWeight(i_ch, iz);
        diff_c[i_ch] = alpha_ch[i_ch] * computeConductionDiffusivity(node_in) +
                       (1.0 - alpha_ch[i_ch]) * computeConductionDiffusivity(node_out);
      }

      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
        auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto mdot_in = (*_mdot_soln)(node_in);
        auto h_in = (*_h_soln)(node_in); // J/kg
        // Exact volume of the cell, whose flow area varies linearly between its two faces
        auto volume = 0.5 * dz * ((*_S_flow_soln)(node_in) + (*_S_flow_soln)(node_out));
        auto mdot_out = (*_mdot_soln)(node_out);

        // Solve the row of the implicit system for the outlet enthalpy of this channel. Its own
        // outlet-node coefficients go to the diagonal; the outlet-node enthalpies of the other
        // channels are taken from _h_soln, which already holds the new values of the channels
        // solved before this one. For alpha < 1, and for the radial and axial conduction terms
        // with any scheme, this is a Gauss-Seidel sweep converged by the outer iterations
        Real diagonal = mdot_out + _TR * (*_rho_soln)(node_out)*volume / _dt;
        // Calculate added enthalpy from heatflux (Pin, Duct)
        Real rhs = mdot_in * h_in + computeAddedHeatPin(i_ch, iz, _scm_assembly) +
                   computeAddedHeatDuct(i_ch, iz, _scm_assembly) +
                   _TR * _rho_soln->old(node_out) * _h_soln->old(node_out) * volume / _dt;
        // Adds coef times the cell-center enthalpy of channel ch, a h_in + (1 - a) h_out with a the
        // interpolation weight of the inlet enthalpy of channel ch, to the left-hand side of this
        // row. Each channel is interpolated with its own weight, so a term that couples two
        // channels transfers the same enthalpy out of one as into the other. Only the outlet
        // enthalpy of this channel is an unknown of the row, so its coefficient goes to the
        // diagonal; the inlet enthalpies and the outlet enthalpies of the other channels are known
        // values and go to the right-hand side
        const auto add_term = [&](Real coef, unsigned int ch)
        {
          const auto a = alpha_ch[ch];
          rhs -= coef * a * (*_h_soln)(_subchannel_mesh.getChannelNode(ch, iz - 1, _scm_assembly));
          if (ch == i_ch)
            diagonal += coef * (1.0 - a);
          else
            rhs -= coef * (1.0 - a) *
                   (*_h_soln)(_subchannel_mesh.getChannelNode(ch, iz, _scm_assembly));
        };

        // Calculate net sum of enthalpy into/out-of channel i from channels j around i
        // (Turbulent diffusion, Diversion Crossflow, Sweep flow Enthalpy, Radial heat conduction)
        unsigned int counter = 0;
        for (auto i_gap : _subchannel_mesh.getChannelGaps(i_ch, _scm_assembly))
        {
          auto chans = _subchannel_mesh.getGapChannels(i_gap, _scm_assembly);
          auto gap = _subchannel_mesh.getGapWidth(iz, i_gap, _scm_assembly);
          auto Sij = dz * gap;
          unsigned int ii_ch = chans.first;  // the first subchannel next to gap i_gap
          unsigned int jj_ch = chans.second; // the second subchannel next to gap i_gap
          auto subch_type_i = _subchannel_mesh.getSubchannelType(ii_ch, _scm_assembly);
          auto subch_type_j = _subchannel_mesh.getSubchannelType(jj_ch, _scm_assembly);
          // Diversion crossflow with the donor enthalpy
          // take care of the sign by applying the map, use donor cell
          if (_Wij(i_gap, iz) > 0.0)
            add_term(_subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                         _Wij(i_gap, iz),
                     ii_ch);
          else if (_Wij(i_gap, iz) < 0.0)
            add_term(_subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                         _Wij(i_gap, iz),
                     jj_ch);
          counter++;
          // SWEEP FLOW is calculated if i_gap is located in the periphery
          // and we have a wire-wrap (if i_gap is in the periphery then i_ch is in the periphery)
          // There are two gaps per periphery subchannel that this is true.
          if ((subch_type_i == EChannelType::CORNER || subch_type_i == EChannelType::EDGE) &&
              (subch_type_j == EChannelType::CORNER || subch_type_j == EChannelType::EDGE) &&
              (wire_lead_length != 0) && (wire_diameter != 0))
          {
            // donor subchannel and node of sweep flow. The donor subchannel is the subchannel next
            // to i_ch that sweep flow, flows from and into i_ch
            auto sweep_donor = _tri_sch_mesh.getSweepFlowChans(i_ch, _scm_assembly).first;
            const auto wsweep = computeSweepFlowMixingParameter(i_gap, iz) * edge_flux_ave * Sij;
            // if one of the neighbor subchannels of the periphery gap is the donor subchannel
            //(the other would be the i_ch) sweep enthalpy flows into i_ch
            if ((ii_ch == sweep_donor) || (jj_ch == sweep_donor))
              add_term(-wsweep, sweep_donor);
            // else sweep enthalpy flows out of i_ch
            else
              add_term(wsweep, i_ch);
          }
          // Turbulent Diffusion, in every gap as in the implicit branch. The mixing closure sets
          // beta, and so W', to zero in gaps without turbulent exchange
          add_term(2.0 * _WijPrime(i_gap, iz), i_ch);
          add_term(-_WijPrime(i_gap, iz), jj_ch);
          add_term(-_WijPrime(i_gap, iz), ii_ch);

          // compute the radial heat conduction through the gaps
          // Distance between the subchannel centers
          const auto dist_ij = _subchannel_mesh.getGapCenterDistance(i_gap, _scm_assembly);

          // Radial conduction at the cell center, as in the implicit branch: the harmonic mean of
          // the cell-center diffusivities of the two channels, and each channel interpolated with
          // its own weight, so the heat leaving one channel enters the other
          const auto other_ch = (i_ch == ii_ch) ? jj_ch : ii_ch;
          const auto A_i = diff_c[i_ch];
          const auto A_j = diff_c[other_ch];
          const auto harm_A = 2.0 * A_i * A_j / (A_i + A_j);
          auto shape_factor =
              0.66 * (pitch / pin_diameter) *
              std::pow((_subchannel_mesh.getGapWidth(iz, i_gap, _scm_assembly) / pin_diameter),
                       -0.3);
          const auto conductance = harm_A * Sij * shape_factor / dist_ij;
          add_term(conductance, i_ch);
          add_term(-conductance, other_ch);
        }

        // Axial heat conduction, with the stencil of the implicit solve: the diffusivity is
        // interpolated and the flow area averaged over the cells below and above the outlet node,
        // whose enthalpy is the unknown of this row
        const auto diff_out = computeConductionDiffusivity(node_out);
        const auto cond_down =
            computeInterpolatedValue(diff_out, computeConductionDiffusivity(node_in)) * 0.5 *
            ((*_S_flow_soln)(node_in) + (*_S_flow_soln)(node_out)) / dz;
        diagonal += cond_down;
        rhs += cond_down * h_in;

        unsigned int nz = _subchannel_mesh.getNumOfAxialCells(_scm_assembly);
        // compute the axial heat conduction between current and upper axial node
        if (iz < nz)
        {
          auto * node_top = _subchannel_mesh.getChannelNode(i_ch, iz + 1, _scm_assembly);
          auto dz_up = z_grid[iz + 1] - z_grid[iz];
          const auto cond_up =
              computeInterpolatedValue(computeConductionDiffusivity(node_top), diff_out) * 0.5 *
              ((*_S_flow_soln)(node_out) + (*_S_flow_soln)(node_top)) / dz_up;
          diagonal += cond_up;
          rhs += cond_up * (*_h_soln)(node_top);
        }

        const auto h_out = rhs / diagonal;
        if (h_out < 0)
        {
          mooseError(name(),
                     " : Calculation of negative Enthalpy h_out = : ",
                     h_out,
                     " Axial Level= : ",
                     iz);
        }
        _h_soln->set(node_out, h_out); // J/kg
      }
    }
  }
  else
  {
    LibmeshPetscCall(MatZeroEntries(_hc_time_derivative_mat));
    LibmeshPetscCall(MatZeroEntries(_hc_advective_derivative_mat));
    LibmeshPetscCall(MatZeroEntries(_hc_cross_derivative_mat));
    LibmeshPetscCall(MatZeroEntries(_hc_axial_heat_conduction_mat));
    LibmeshPetscCall(MatZeroEntries(_hc_radial_heat_conduction_mat));
    LibmeshPetscCall(MatZeroEntries(_hc_sweep_enthalpy_mat));

    LibmeshPetscCall(VecZeroEntries(_hc_time_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_advective_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_cross_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_added_heat_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_axial_heat_conduction_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_radial_heat_conduction_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_sweep_enthalpy_rhs));

    // Thermal conductivity and specific heat are needed at every node many times during the
    // assembly; evaluate each node once. Pressure and temperature do not change during assembly.
    // The caches are keyed by node id, so they hold only the subchannel nodes of the block whatever
    // the numbering of the mesh nodes.
    std::unordered_map<dof_id_type, Real> k_cache;
    std::unordered_map<dof_id_type, Real> cp_cache;
    auto thermalConductivity = [&](const Node * node)
    {
      const auto [it, inserted] = k_cache.try_emplace(node->id());
      if (inserted)
        it->second = _fp->k_from_p_T((*_P_soln)(node) + getOutletPressure(), (*_T_soln)(node));
      return it->second;
    };
    auto specificHeat = [&](const Node * node)
    {
      const auto [it, inserted] = cp_cache.try_emplace(node->id());
      if (inserted)
        it->second = _fp->cp_from_p_T((*_P_soln)(node) + getOutletPressure(), (*_T_soln)(node));
      return it->second;
    };

    LibmeshPetscCall(MatZeroEntries(_hc_sys_h_mat));
    LibmeshPetscCall(VecZeroEntries(_hc_sys_h_rhs));

    for (const auto iz : make_range(first_node, last_node + 1))
    {
      auto dz = _z_grid[iz] - _z_grid[iz - 1];
      auto pitch = _subchannel_mesh.getPitch(_scm_assembly);
      auto pin_diameter = _subchannel_mesh.getPinDiameter(_scm_assembly);
      auto iz_ind = iz - first_node;

      // Calculation of average mass flux of all periphery subchannels, used by the sweep flow
      Real mdot_sum = 0.0;
      Real si_sum = 0.0;
      for (const auto i_ch : make_range(_n_channels))
      {
        const auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
        if (subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER)
        {
          const auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
          mdot_sum += (*_mdot_soln)(node_in);
          si_sum += (*_S_flow_soln)(node_in);
        }
      }
      const Real edge_flux_ave = mdot_sum / si_sum;

      // Cell-center interpolation weight and conduction diffusivity k / cp of every channel.
      // Radial conduction through a gap needs both for the two channels of the gap
      std::vector<PetscScalar> alpha_ch(_n_channels);
      std::vector<Real> diff_c(_n_channels);
      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
        auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        alpha_ch[i_ch] = computeEnthalpyInterpolationWeight(i_ch, iz);
        diff_c[i_ch] =
            alpha_ch[i_ch] * thermalConductivity(node_in) / specificHeat(node_in) +
            (1.0 - alpha_ch[i_ch]) * thermalConductivity(node_out) / specificHeat(node_out);
      }

      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
        auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto S_in = (*_S_flow_soln)(node_in);
        auto S_out = (*_S_flow_soln)(node_out);
        // Exact volume of the cell, whose flow area varies linearly between its two faces
        auto volume = 0.5 * dz * (S_in + S_out);
        const auto alpha = alpha_ch[i_ch];

        // Keep temporal storage independent of the spatial interpolation scheme. Applying the
        // upwind coefficient to this term puts the storage on the upstream node and makes the
        // small-timestep matrix singular in the upwind limit.
        PetscInt row_tt = i_ch + _n_channels * iz_ind;
        PetscInt col_tt = i_ch + _n_channels * iz_ind;
        PetscScalar value_tt = _TR * (*_rho_soln)(node_out)*volume / _dt;
        LibmeshPetscCall(MatSetValues(
            _hc_time_derivative_mat, 1, &row_tt, 1, &col_tt, &value_tt, INSERT_VALUES));

        PetscScalar value_vec_tt =
            _TR * _rho_soln->old(node_out) * _h_soln->old(node_out) * volume / _dt;
        PetscInt row_vec_tt = i_ch + _n_channels * iz_ind;
        LibmeshPetscCall(
            VecSetValues(_hc_time_derivative_rhs, 1, &row_vec_tt, &value_vec_tt, ADD_VALUES));

        // Advective derivative term. mdot and h are face values, so the axial enthalpy flux
        // through a face is mdot * h at that face and needs no interpolation
        if (iz == first_node)
        {
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscScalar value_at = (*_mdot_soln)(node_in) * (*_h_soln)(node_in);
          LibmeshPetscCall(
              VecSetValues(_hc_advective_derivative_rhs, 1, &row_at, &value_at, ADD_VALUES));
        }
        else
        {
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscInt col_at = i_ch + _n_channels * (iz_ind - 1);
          PetscScalar value_at = -1.0 * (*_mdot_soln)(node_in);
          LibmeshPetscCall(MatSetValues(
              _hc_advective_derivative_mat, 1, &row_at, 1, &col_at, &value_at, ADD_VALUES));
        }

        PetscInt row_at = i_ch + _n_channels * iz_ind;
        PetscInt col_at = i_ch + _n_channels * iz_ind;
        PetscScalar value_at = (*_mdot_soln)(node_out);
        LibmeshPetscCall(MatSetValues(
            _hc_advective_derivative_mat, 1, &row_at, 1, &col_at, &value_at, ADD_VALUES));

        // Axial heat conduction
        auto * node_center = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto K_center = thermalConductivity(node_center);
        auto cp_center = specificHeat(node_center);
        auto diff_center = K_center / (cp_center + 1e-15);

        if (iz == first_node)
        {
          auto * node_top = _subchannel_mesh.getChannelNode(i_ch, iz + 1, _scm_assembly);
          auto * node_bottom = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
          auto K_bottom = thermalConductivity(node_bottom);
          auto K_top = thermalConductivity(node_top);
          auto cp_bottom = specificHeat(node_bottom);
          auto cp_top = specificHeat(node_top);
          auto diff_bottom = K_bottom / (cp_bottom + 1e-15);
          auto diff_top = K_top / (cp_top + 1e-15);

          auto dz_up = _z_grid[iz + 1] - _z_grid[iz];
          auto dz_down = _z_grid[iz] - _z_grid[iz - 1];
          // Exact cell averages of the linearly varying flow area
          auto S_up = 0.5 * ((*_S_flow_soln)(node_center) + (*_S_flow_soln)(node_top));
          auto S_down = 0.5 * ((*_S_flow_soln)(node_bottom) + (*_S_flow_soln)(node_center));
          auto diff_up = computeInterpolatedValue(diff_top, diff_center);
          auto diff_down = computeInterpolatedValue(diff_center, diff_bottom);

          // Diagonal  value
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscInt col_at = i_ch + _n_channels * iz_ind;
          PetscScalar value_at = diff_up * S_up / dz_up + diff_down * S_down / dz_down;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

          // Bottom value
          value_at = 1.0 * diff_down * S_down / dz_down * (*_h_soln)(node_bottom);
          LibmeshPetscCall(
              VecSetValues(_hc_axial_heat_conduction_rhs, 1, &row_at, &value_at, ADD_VALUES));

          // Top value
          col_at = i_ch + _n_channels * (iz_ind + 1);
          value_at = -diff_up * S_up / dz_up;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));
        }
        else if (iz == last_node)
        {
          auto * node_bottom = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
          auto K_bottom = thermalConductivity(node_bottom);
          auto cp_bottom = specificHeat(node_bottom);
          auto diff_bottom = K_bottom / (cp_bottom + 1e-15);

          auto dz_down = _z_grid[iz] - _z_grid[iz - 1];
          auto S_down = 0.5 * ((*_S_flow_soln)(node_center) + (*_S_flow_soln)(node_bottom));
          auto diff_down = 0.5 * (diff_center + diff_bottom);

          // Diagonal  value
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscInt col_at = i_ch + _n_channels * iz_ind;
          PetscScalar value_at = diff_down * S_down / dz_down;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

          // Bottom value
          col_at = i_ch + _n_channels * (iz_ind - 1);
          value_at = -diff_down * S_down / dz_down;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

          // No conduction term for the outlet face: the two entries above are equal and opposite,
          // so the row conducts only with the cell below and the outlet is modeled as adiabatic
          // (zero enthalpy gradient). This neglects conduction into an outlet plenum, which is not
          // part of the domain, and it is why the conduction of the block loses heat only through
          // the inlet, where the enthalpy is prescribed (see
          // SCMInletConductionHeatRatePostprocessor). The outflow enthalpy the flow itself carries
          // is already in the advective term, whose diagonal holds mdot of this face for every cell
          // including this one.
        }
        else
        {
          auto * node_top = _subchannel_mesh.getChannelNode(i_ch, iz + 1, _scm_assembly);
          auto * node_bottom = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
          auto K_bottom = thermalConductivity(node_bottom);
          auto K_top = thermalConductivity(node_top);
          auto cp_bottom = specificHeat(node_bottom);
          auto cp_top = specificHeat(node_top);
          auto diff_bottom = K_bottom / (cp_bottom + 1e-15);
          auto diff_top = K_top / (cp_top + 1e-15);

          auto dz_up = _z_grid[iz + 1] - _z_grid[iz];
          auto dz_down = _z_grid[iz] - _z_grid[iz - 1];
          // Exact cell averages of the linearly varying flow area
          auto S_up = 0.5 * ((*_S_flow_soln)(node_center) + (*_S_flow_soln)(node_top));
          auto S_down = 0.5 * ((*_S_flow_soln)(node_bottom) + (*_S_flow_soln)(node_center));
          auto diff_up = computeInterpolatedValue(diff_top, diff_center);
          auto diff_down = computeInterpolatedValue(diff_center, diff_bottom);

          // Diagonal value
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscInt col_at = i_ch + _n_channels * iz_ind;
          PetscScalar value_at = diff_up * S_up / dz_up + diff_down * S_down / dz_down;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

          // Bottom value
          col_at = i_ch + _n_channels * (iz_ind - 1);
          value_at = -diff_down * S_down / dz_down;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

          // Top value
          col_at = i_ch + _n_channels * (iz_ind + 1);
          value_at = -diff_up * S_up / dz_up;
          LibmeshPetscCall(MatSetValues(
              _hc_axial_heat_conduction_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));
        }

        // Radial Terms
        unsigned int counter = 0;
        unsigned int cross_index = iz;
        // Real radial_heat_conduction(0.0);
        for (auto i_gap : _subchannel_mesh.getChannelGaps(i_ch, _scm_assembly))
        {
          auto chans = _subchannel_mesh.getGapChannels(i_gap, _scm_assembly);
          unsigned int ii_ch = chans.first;
          unsigned int jj_ch = chans.second;
          auto * node_in_i = _subchannel_mesh.getChannelNode(ii_ch, iz - 1, _scm_assembly);
          auto * node_in_j = _subchannel_mesh.getChannelNode(jj_ch, iz - 1, _scm_assembly);
          PetscScalar h_star;
          // figure out donor axial velocity
          if (_Wij(i_gap, cross_index) > 0.0)
          {
            if (iz == first_node)
            {
              h_star = (*_h_soln)(node_in_i);
              PetscScalar value_vec_ct =
                  -1.0 * alpha_ch[ii_ch] *
                  _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                  _Wij(i_gap, cross_index) * h_star;
              PetscInt row_vec_ct = i_ch + _n_channels * iz_ind;
              LibmeshPetscCall(VecSetValues(
                  _hc_cross_derivative_rhs, 1, &row_vec_ct, &value_vec_ct, ADD_VALUES));
            }
            else
            {
              PetscScalar value_ct =
                  alpha_ch[ii_ch] *
                  _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                  _Wij(i_gap, cross_index);
              PetscInt row_ct = i_ch + _n_channels * iz_ind;
              PetscInt col_ct = ii_ch + _n_channels * (iz_ind - 1);
              LibmeshPetscCall(MatSetValues(
                  _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_ct, ADD_VALUES));
            }
            PetscScalar value_ct = (1.0 - alpha_ch[ii_ch]) *
                                   _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                                   _Wij(i_gap, cross_index);
            PetscInt row_ct = i_ch + _n_channels * iz_ind;
            PetscInt col_ct = ii_ch + _n_channels * iz_ind;
            LibmeshPetscCall(MatSetValues(
                _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_ct, ADD_VALUES));
          }
          else if (_Wij(i_gap, cross_index) < 0.0) // _Wij=0 operations not necessary
          {
            if (iz == first_node)
            {
              h_star = (*_h_soln)(node_in_j);
              PetscScalar value_vec_ct =
                  -1.0 * alpha_ch[jj_ch] *
                  _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                  _Wij(i_gap, cross_index) * h_star;
              PetscInt row_vec_ct = i_ch + _n_channels * iz_ind;
              LibmeshPetscCall(VecSetValues(
                  _hc_cross_derivative_rhs, 1, &row_vec_ct, &value_vec_ct, ADD_VALUES));
            }
            else
            {
              PetscScalar value_ct =
                  alpha_ch[jj_ch] *
                  _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                  _Wij(i_gap, cross_index);
              PetscInt row_ct = i_ch + _n_channels * iz_ind;
              PetscInt col_ct = jj_ch + _n_channels * (iz_ind - 1);
              LibmeshPetscCall(MatSetValues(
                  _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_ct, ADD_VALUES));
            }
            PetscScalar value_ct = (1.0 - alpha_ch[jj_ch]) *
                                   _subchannel_mesh.getCrossflowSign(i_ch, counter, _scm_assembly) *
                                   _Wij(i_gap, cross_index);
            PetscInt row_ct = i_ch + _n_channels * iz_ind;
            PetscInt col_ct = jj_ch + _n_channels * iz_ind;
            LibmeshPetscCall(MatSetValues(
                _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_ct, ADD_VALUES));
          }

          // Turbulent cross flows
          if (iz == first_node)
          {
            PetscScalar value_vec_ct =
                -2.0 * alpha * (*_h_soln)(node_in)*_WijPrime(i_gap, cross_index);
            value_vec_ct += alpha_ch[jj_ch] * (*_h_soln)(node_in_j)*_WijPrime(i_gap, cross_index);
            value_vec_ct += alpha_ch[ii_ch] * (*_h_soln)(node_in_i)*_WijPrime(i_gap, cross_index);
            PetscInt row_vec_ct = i_ch + _n_channels * iz_ind;
            LibmeshPetscCall(
                VecSetValues(_hc_cross_derivative_rhs, 1, &row_vec_ct, &value_vec_ct, ADD_VALUES));
          }
          else
          {
            PetscScalar value_center_ct = 2.0 * alpha * _WijPrime(i_gap, cross_index);
            PetscInt row_ct = i_ch + _n_channels * iz_ind;
            PetscInt col_ct = i_ch + _n_channels * (iz_ind - 1);
            LibmeshPetscCall(MatSetValues(
                _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_center_ct, ADD_VALUES));

            PetscScalar value_left_ct = -1.0 * alpha_ch[jj_ch] * _WijPrime(i_gap, cross_index);
            row_ct = i_ch + _n_channels * iz_ind;
            col_ct = jj_ch + _n_channels * (iz_ind - 1);
            LibmeshPetscCall(MatSetValues(
                _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_left_ct, ADD_VALUES));

            PetscScalar value_right_ct = -1.0 * alpha_ch[ii_ch] * _WijPrime(i_gap, cross_index);
            row_ct = i_ch + _n_channels * iz_ind;
            col_ct = ii_ch + _n_channels * (iz_ind - 1);
            LibmeshPetscCall(MatSetValues(
                _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_right_ct, ADD_VALUES));
          }
          PetscScalar value_center_ct = 2.0 * (1.0 - alpha) * _WijPrime(i_gap, cross_index);
          PetscInt row_ct = i_ch + _n_channels * iz_ind;
          PetscInt col_ct = i_ch + _n_channels * iz_ind;
          LibmeshPetscCall(MatSetValues(
              _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_center_ct, ADD_VALUES));

          PetscScalar value_left_ct =
              -1.0 * (1.0 - alpha_ch[jj_ch]) * _WijPrime(i_gap, cross_index);
          row_ct = i_ch + _n_channels * iz_ind;
          col_ct = jj_ch + _n_channels * iz_ind;
          LibmeshPetscCall(MatSetValues(
              _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_left_ct, ADD_VALUES));

          PetscScalar value_right_ct =
              -1.0 * (1.0 - alpha_ch[ii_ch]) * _WijPrime(i_gap, cross_index);
          row_ct = i_ch + _n_channels * iz_ind;
          col_ct = ii_ch + _n_channels * iz_ind;
          LibmeshPetscCall(MatSetValues(
              _hc_cross_derivative_mat, 1, &row_ct, 1, &col_ct, &value_right_ct, ADD_VALUES));

          // Radial heat conduction
          // Distance between the subchannel centers
          const auto dist_ij = _subchannel_mesh.getGapCenterDistance(i_gap, _scm_assembly);

          // Radial conduction acts over the cell: the harmonic mean of the cell-center
          // diffusivities of the two channels, times the difference of their cell-center
          // enthalpies. Each channel is interpolated with its own weight, so the flux leaving one
          // channel enters the other
          auto Sij = dz * _subchannel_mesh.getGapWidth(iz, i_gap, _scm_assembly);
          const auto other_ch = (i_ch == ii_ch) ? jj_ch : ii_ch;
          const auto A_i = diff_c[i_ch];
          const auto A_j = diff_c[other_ch];
          auto harm_A = 2.0 * A_i * A_j / (A_i + A_j);
          auto shape_factor =
              0.66 * (pitch / pin_diameter) *
              std::pow((_subchannel_mesh.getGapWidth(iz, i_gap, _scm_assembly) / pin_diameter),
                       -0.3);
          // Conductance of the gap in kg/s: multiplied by the difference of the cell-center
          // enthalpies of the two channels, it gives the conducted heat rate
          const auto conductance = harm_A * shape_factor * Sij / dist_ij;
          const auto alpha_other = alpha_ch[other_ch];

          // Each gap is visited once from each of its two channels, so only the row of the
          // current channel is written here
          // value_rc and value_vec_rc are the radial conduction entries of the matrix and RHS
          row_ct = i_ch + _n_channels * iz_ind;
          if (iz == first_node)
          {
            auto * node_in_other = _subchannel_mesh.getChannelNode(other_ch, iz - 1, _scm_assembly);
            PetscScalar value_vec_rc = -conductance * (alpha * (*_h_soln)(node_in)-alpha_other *
                                                       (*_h_soln)(node_in_other));
            LibmeshPetscCall(VecSetValues(
                _hc_radial_heat_conduction_rhs, 1, &row_ct, &value_vec_rc, ADD_VALUES));
          }
          else
          {
            PetscScalar value_rc = conductance * alpha;
            col_ct = i_ch + _n_channels * (iz_ind - 1);
            LibmeshPetscCall(MatSetValues(
                _hc_radial_heat_conduction_mat, 1, &row_ct, 1, &col_ct, &value_rc, ADD_VALUES));
            value_rc = -conductance * alpha_other;
            col_ct = other_ch + _n_channels * (iz_ind - 1);
            LibmeshPetscCall(MatSetValues(
                _hc_radial_heat_conduction_mat, 1, &row_ct, 1, &col_ct, &value_rc, ADD_VALUES));
          }
          PetscScalar value_rc = conductance * (1.0 - alpha);
          col_ct = i_ch + _n_channels * iz_ind;
          LibmeshPetscCall(MatSetValues(
              _hc_radial_heat_conduction_mat, 1, &row_ct, 1, &col_ct, &value_rc, ADD_VALUES));
          value_rc = -conductance * (1.0 - alpha_other);
          col_ct = other_ch + _n_channels * iz_ind;
          LibmeshPetscCall(MatSetValues(
              _hc_radial_heat_conduction_mat, 1, &row_ct, 1, &col_ct, &value_rc, ADD_VALUES));
          counter++;
        }

        // Compute the sweep flow enthalpy change
        auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
        PetscScalar sweep_enthalpy = 0.0;
        if ((subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER) &&
            (wire_diameter != 0.0) && (wire_lead_length != 0.0))
        {
          auto beta_in = std::numeric_limits<double>::quiet_NaN();
          auto beta_out = std::numeric_limits<double>::quiet_NaN();
          // donor sweep channel for i_ch
          auto sweep_donor = _tri_sch_mesh.getSweepFlowChans(i_ch, _scm_assembly).first;
          auto * node_sweep_donor =
              _subchannel_mesh.getChannelNode(sweep_donor, iz - 1, _scm_assembly);
          // Calculation of turbulent mixing parameter
          for (auto i_gap : _subchannel_mesh.getChannelGaps(i_ch, _scm_assembly))
          {
            auto chans = _subchannel_mesh.getGapChannels(i_gap, _scm_assembly);
            unsigned int ii_ch = chans.first;
            unsigned int jj_ch = chans.second;
            auto subch_type_i = _subchannel_mesh.getSubchannelType(ii_ch, _scm_assembly);
            auto subch_type_j = _subchannel_mesh.getSubchannelType(jj_ch, _scm_assembly);
            if ((subch_type_i == EChannelType::CORNER || subch_type_i == EChannelType::EDGE) &&
                (subch_type_j == EChannelType::CORNER || subch_type_j == EChannelType::EDGE))
            {
              if ((ii_ch == sweep_donor) || (jj_ch == sweep_donor))
              {
                beta_in = computeSweepFlowMixingParameter(i_gap, iz);
              }
              else
              {
                beta_out = computeSweepFlowMixingParameter(i_gap, iz);
              }
            }
          }
          // Abort execution if required values are unset
          mooseAssert(!std::isnan(beta_in),
                      "beta_in was not set. Check gap logic for i_ch = " + std::to_string(i_ch) +
                          ", iz = " + std::to_string(iz));
          mooseAssert(!std::isnan(beta_out),
                      "beta_out was not set. Check gap logic for i_ch = " + std::to_string(i_ch) +
                          ", iz = " + std::to_string(iz));

          auto gap = _tri_sch_mesh.getDuctToPinGap(_scm_assembly);
          auto Sij = dz * gap;
          auto wsweep_in = edge_flux_ave * beta_in * Sij;
          auto wsweep_out = edge_flux_ave * beta_out * Sij;
          auto sweep_hin = (*_h_soln)(node_sweep_donor);
          auto sweep_hout = (*_h_soln)(node_in);
          sweep_enthalpy =
              (alpha_ch[sweep_donor] * wsweep_in * sweep_hin - alpha * wsweep_out * sweep_hout);

          // Sweep flow acts over the cell, so the enthalpies are interpolated to the cell center
          PetscInt row_sh = i_ch + _n_channels * iz_ind;
          if (iz == first_node)
          {
            PetscScalar value_hs = sweep_enthalpy;
            LibmeshPetscCall(
                VecSetValues(_hc_sweep_enthalpy_rhs, 1, &row_sh, &value_hs, ADD_VALUES));
          }
          else
          {
            PetscInt col_sh = i_ch + _n_channels * (iz_ind - 1);
            PetscScalar value_sh = alpha * wsweep_out;
            LibmeshPetscCall(MatSetValues(
                _hc_sweep_enthalpy_mat, 1, &row_sh, 1, &col_sh, &value_sh, ADD_VALUES));
            col_sh = sweep_donor + _n_channels * (iz_ind - 1);
            value_sh = -alpha_ch[sweep_donor] * wsweep_in;
            LibmeshPetscCall(MatSetValues(
                _hc_sweep_enthalpy_mat, 1, &row_sh, 1, &col_sh, &value_sh, ADD_VALUES));
          }
          PetscInt col_sh = i_ch + _n_channels * iz_ind;
          PetscScalar value_sh = (1.0 - alpha) * wsweep_out;
          LibmeshPetscCall(
              MatSetValues(_hc_sweep_enthalpy_mat, 1, &row_sh, 1, &col_sh, &value_sh, ADD_VALUES));
          col_sh = sweep_donor + _n_channels * iz_ind;
          value_sh = -(1.0 - alpha_ch[sweep_donor]) * wsweep_in;
          LibmeshPetscCall(
              MatSetValues(_hc_sweep_enthalpy_mat, 1, &row_sh, 1, &col_sh, &value_sh, ADD_VALUES));
        }

        // Add heat enthalpy from pin and/or duct
        PetscScalar added_enthalpy = computeAddedHeatPin(i_ch, iz, _scm_assembly);
        added_enthalpy += computeAddedHeatDuct(i_ch, iz, _scm_assembly);
        PetscInt row_vec_ht = i_ch + _n_channels * iz_ind;
        LibmeshPetscCall(
            VecSetValues(_hc_added_heat_rhs, 1, &row_vec_ht, &added_enthalpy, ADD_VALUES));
      }
    }
    // Assembling system
    LibmeshPetscCall(MatAssemblyBegin(_hc_time_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_time_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_advective_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_advective_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_cross_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_cross_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_axial_heat_conduction_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_axial_heat_conduction_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_radial_heat_conduction_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_radial_heat_conduction_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_sweep_enthalpy_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_sweep_enthalpy_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_sys_h_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_sys_h_mat, MAT_FINAL_ASSEMBLY));
    // Add all matrices together
    LibmeshPetscCall(addTermMatrices(_hc_sys_h_mat,
                                     {_hc_time_derivative_mat,
                                      _hc_advective_derivative_mat,
                                      _hc_cross_derivative_mat,
                                      _hc_axial_heat_conduction_mat,
                                      _hc_radial_heat_conduction_mat,
                                      _hc_sweep_enthalpy_mat},
                                     _hc_sys_h_pattern_set));
    if (_verbose_subchannel)
      _console << "Block: " << iblock << " - Enthalpy conservation matrix assembled" << std::endl;
    // RHS
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_time_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_advective_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_cross_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_added_heat_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_axial_heat_conduction_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_radial_heat_conduction_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_sweep_enthalpy_rhs));

    // Use system to solve for and populate enthalpy
    LibmeshPetscCall(this->solveAndPopulateEnthalpy(
        _hc_sys_h_mat, _hc_sys_h_rhs, first_node, last_node, "h_sys_"));
  }
}
