//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "QuadSubChannel1PhaseProblem.h"
#include "AuxiliarySystem.h"
#include "SCM.h"
#include "SinglePhaseFluidProperties.h"

registerMooseObject("SubChannelApp", QuadSubChannel1PhaseProblem);

InputParameters
QuadSubChannel1PhaseProblem::validParams()
{
  InputParameters params = SubChannel1PhaseProblem::validParams();
  params.addClassDescription(
      "Solver class for subchannels in a square lattice assembly and bare fuel pins");
  return params;
}

QuadSubChannel1PhaseProblem::QuadSubChannel1PhaseProblem(const InputParameters & params)
  : SubChannel1PhaseProblem(params), _subchannel_mesh(SCM::getMesh<QuadSubChannelMesh>(_mesh))
{
}

void
QuadSubChannel1PhaseProblem::initializeSolution()
{
  detectDeformation();

  /// update surface area, wetted perimeter based on: Dpin, displacement
  if (_deformation)
  {
    _console << " =========== DEFORMATION RECALCULATION ACTIVATED ============== " << std::endl;
    Real standard_area, additional_area, wetted_perimeter, displaced_area;
    auto pitch = _subchannel_mesh.getPitch(_scm_assembly);
    auto side_gap = _subchannel_mesh.getSideGap(_scm_assembly);
    auto z_blockage = _subchannel_mesh.getZBlockage(_scm_assembly);
    auto index_blockage = _subchannel_mesh.getIndexBlockage(_scm_assembly);
    auto reduction_blockage = _subchannel_mesh.getReductionBlockage(_scm_assembly);
    for (const auto iz : make_range(_n_cells + 1))
    {
      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, _scm_assembly);
        auto Z = _z_grid[iz];
        Real rod_area = 0.0;
        Real rod_perimeter = 0.0;
        for (auto i_pin : _subchannel_mesh.getChannelPins(i_ch, _scm_assembly))
        {
          auto * pin_node = _subchannel_mesh.getPinNode(i_pin, iz, _scm_assembly);
          rod_area += 0.25 * 0.25 * M_PI * (*_Dpin_soln)(pin_node) * (*_Dpin_soln)(pin_node);
          rod_perimeter += 0.25 * M_PI * (*_Dpin_soln)(pin_node);
        }

        if (subch_type == EChannelType::CORNER)
        {
          standard_area = 0.25 * pitch * pitch;
          displaced_area = (2 * side_gap + pitch) * (*_displacement_soln)(node) / sqrt(2) +
                           (*_displacement_soln)(node) * (*_displacement_soln)(node) / 2;
          additional_area = pitch * side_gap + side_gap * side_gap;
          wetted_perimeter =
              rod_perimeter + pitch + 2 * side_gap + 2 * (*_displacement_soln)(node) / sqrt(2);
        }
        else if (subch_type == EChannelType::EDGE)
        {
          standard_area = 0.5 * pitch * pitch;
          additional_area = pitch * side_gap;
          displaced_area = pitch * (*_displacement_soln)(node);
          wetted_perimeter = rod_perimeter + pitch;
        }
        else
        {
          standard_area = pitch * pitch;
          displaced_area = 0.0;
          additional_area = 0.0;
          wetted_perimeter = rod_perimeter;
        }

        /// Calculate subchannel area
        auto subchannel_area = displaced_area + standard_area + additional_area - rod_area;

        /// Correct subchannel area and wetted perimeter in case of overlapping pins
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

        /// Apply area reduction on subchannels affected by blockage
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
    /// update map of gap between pins (gij) based on: Dpin, displacement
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
          _subchannel_mesh.setGapWidth(iz,
                                       i_gap,
                                       (pitch - (*_Dpin_soln)(pin_node_1)) / 2.0 + side_gap +
                                           displacement,
                                       _scm_assembly);
        }
        else // center gap
        {
          _subchannel_mesh.setGapWidth(iz,
                                       i_gap,
                                       pitch - (*_Dpin_soln)(pin_node_1) / 2.0 -
                                           (*_Dpin_soln)(pin_node_2) / 2.0,
                                       _scm_assembly);
        }
        // if pins come in contact, the gap is zero
        if (_subchannel_mesh.getGapWidth(iz, i_gap, _scm_assembly) <= 0.0)
          _subchannel_mesh.setGapWidth(iz, i_gap, 0.0, _scm_assembly);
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
QuadSubChannel1PhaseProblem::computeAddedHeatPin(unsigned int i_ch,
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
    auto heat_rate_in = 0.0;
    auto heat_rate_out = 0.0;
    for (auto i_pin : _subchannel_mesh.getChannelPins(i_ch, assembly))
    {
      auto * node_in = _subchannel_mesh.getPinNode(i_pin, iz - 1, assembly);
      auto * node_out = _subchannel_mesh.getPinNode(i_pin, iz, assembly);
      heat_rate_out += 0.25 * (*_q_prime_soln)(node_out);
      heat_rate_in += 0.25 * (*_q_prime_soln)(node_in);
    }
    return (heat_rate_in + heat_rate_out) * dz / 2.0;
  }
  else
    return 0.0;
}

Real
QuadSubChannel1PhaseProblem::getSubChannelPeripheralDuctWidth(unsigned int i_ch,
                                                              unsigned int assembly) const
{
  auto subch_type = _subchannel_mesh.getSubchannelType(i_ch, assembly);
  if (subch_type == EChannelType::EDGE || subch_type == EChannelType::CORNER)
  {
    auto width = _subchannel_mesh.getPitch(assembly);
    if (subch_type == EChannelType::CORNER)
      width += 2.0 * _subchannel_mesh.getSideGap(assembly);
    return width;
  }
  else
    mooseError("Channel is not a perimetric subchannel ");
}

void
QuadSubChannel1PhaseProblem::solveh(int iblock)
{
  unsigned int last_node = (iblock + 1) * _block_size;
  unsigned int first_node = iblock * _block_size + 1;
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
      auto dz = _z_grid[iz] - _z_grid[iz - 1];
      // Cell-center interpolation weight of every channel. A term that couples two channels
      // interpolates the enthalpy of each with its own weight, so the enthalpy leaving one channel
      // through a gap is the enthalpy the other receives
      std::vector<PetscScalar> alpha_ch(_n_channels);
      for (const auto i_ch : make_range(_n_channels))
        alpha_ch[i_ch] = computeEnthalpyInterpolationWeight(i_ch, iz);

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
        // solved before this one. For alpha < 1 this is a Gauss-Seidel sweep over the channels of
        // the level, converged by the outer iterations; with upwind (alpha = 1) the outlet-node
        // enthalpies of the other channels drop out and the level is marched exactly
        Real diagonal = mdot_out + _TR * (*_rho_soln)(node_out)*volume / _dt;
        Real rhs = mdot_in * h_in + computeAddedHeatPin(i_ch, iz, _scm_assembly) +
                   _TR * _rho_soln->old(node_out) * _h_soln->old(node_out) * volume / _dt;
        // Adds coef times the cell-center enthalpy of channel ch, alpha h_in + (1 - alpha) h_out
        // with alpha the interpolation weight of the inlet enthalpy of channel ch, to the left-hand
        // side of this row. Only the outlet enthalpy of this channel is an unknown of the row, so
        // its coefficient goes to the diagonal; the inlet enthalpies and the outlet enthalpies of
        // the other channels are known values and go to the right-hand side
        const auto add_term = [&](Real coef, unsigned int ch)
        {
          const auto alpha = alpha_ch[ch];
          rhs -=
              coef * alpha * (*_h_soln)(_subchannel_mesh.getChannelNode(ch, iz - 1, _scm_assembly));
          if (ch == i_ch)
            diagonal += coef * (1.0 - alpha);
          else
            rhs -= coef * (1.0 - alpha) *
                   (*_h_soln)(_subchannel_mesh.getChannelNode(ch, iz, _scm_assembly));
        };
        // Calculate sum of crossflow into channel i from channels j around i
        unsigned int counter = 0;
        for (auto i_gap : _subchannel_mesh.getChannelGaps(i_ch, _scm_assembly))
        {
          auto chans = _subchannel_mesh.getGapChannels(i_gap, _scm_assembly);
          unsigned int ii_ch = chans.first;
          // i is always the smallest and first index in the mapping
          unsigned int jj_ch = chans.second;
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
          // Turbulent mixing
          add_term(2.0 * _WijPrime(i_gap, iz), i_ch);
          add_term(-_WijPrime(i_gap, iz), jj_ch);
          add_term(-_WijPrime(i_gap, iz), ii_ch);
          counter++;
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
    LibmeshPetscCall(VecZeroEntries(_hc_time_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_advective_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_cross_derivative_rhs));
    LibmeshPetscCall(VecZeroEntries(_hc_added_heat_rhs));
    LibmeshPetscCall(MatZeroEntries(_hc_sys_h_mat));
    LibmeshPetscCall(VecZeroEntries(_hc_sys_h_rhs));
    for (const auto iz : make_range(first_node, last_node + 1))
    {
      auto dz = _z_grid[iz] - _z_grid[iz - 1];
      auto iz_ind = iz - first_node;
      // Cell-center interpolation weight of every channel. A term that couples two channels
      // interpolates the enthalpy of each with its own weight, so the enthalpy leaving one channel
      // through a gap is the enthalpy the other receives
      std::vector<PetscScalar> alpha_ch(_n_channels);
      for (const auto i_ch : make_range(_n_channels))
        alpha_ch[i_ch] = computeEnthalpyInterpolationWeight(i_ch, iz);

      for (const auto i_ch : make_range(_n_channels))
      {
        auto * node_in = _subchannel_mesh.getChannelNode(i_ch, iz - 1, _scm_assembly);
        auto * node_out = _subchannel_mesh.getChannelNode(i_ch, iz, _scm_assembly);
        auto S_in = (*_S_flow_soln)(node_in);
        auto S_out = (*_S_flow_soln)(node_out);
        // Exact volume of the cell, whose flow area varies linearly between its two faces
        auto volume = 0.5 * dz * (S_in + S_out);

        // interpolation weight coefficient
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

        /// Advective derivative term
        if (iz == first_node)
        {
          PetscScalar value_vec_at = (*_mdot_soln)(node_in) * (*_h_soln)(node_in);
          PetscInt row_vec_at = i_ch + _n_channels * iz_ind;
          LibmeshPetscCall(VecSetValues(
              _hc_advective_derivative_rhs, 1, &row_vec_at, &value_vec_at, ADD_VALUES));
        }
        else
        {
          PetscInt row_at = i_ch + _n_channels * iz_ind;
          PetscInt col_at = i_ch + _n_channels * (iz_ind - 1);
          PetscScalar value_at = -1.0 * (*_mdot_soln)(node_in);
          LibmeshPetscCall(MatSetValues(
              _hc_advective_derivative_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));
        }

        // Adding diagonal elements
        PetscInt row_at = i_ch + _n_channels * iz_ind;
        PetscInt col_at = i_ch + _n_channels * iz_ind;
        PetscScalar value_at = (*_mdot_soln)(node_out);
        LibmeshPetscCall(MatSetValues(
            _hc_advective_derivative_mat, 1, &row_at, 1, &col_at, &value_at, INSERT_VALUES));

        /// Cross derivative term
        unsigned int counter = 0;
        unsigned int cross_index = iz; // iz-1;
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
          counter++;
        }

        /// Added heat enthalpy
        PetscScalar added_enthalpy = computeAddedHeatPin(i_ch, iz, _scm_assembly);
        PetscInt row_vec_ht = i_ch + _n_channels * iz_ind;
        LibmeshPetscCall(
            VecSetValues(_hc_added_heat_rhs, 1, &row_vec_ht, &added_enthalpy, ADD_VALUES));
      }
    }
    /// Assembling system
    LibmeshPetscCall(MatAssemblyBegin(_hc_time_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_time_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_advective_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_advective_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_cross_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_cross_derivative_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyBegin(_hc_sys_h_mat, MAT_FINAL_ASSEMBLY));
    LibmeshPetscCall(MatAssemblyEnd(_hc_sys_h_mat, MAT_FINAL_ASSEMBLY));
    // Matrix
    LibmeshPetscCall(addTermMatrices(
        _hc_sys_h_mat,
        {_hc_time_derivative_mat, _hc_advective_derivative_mat, _hc_cross_derivative_mat},
        _hc_sys_h_pattern_set));
    if (_verbose_subchannel)
      _console << "Block: " << iblock << " - Enthalpy conservation matrix assembled" << std::endl;
    // RHS
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_time_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_advective_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_cross_derivative_rhs));
    LibmeshPetscCall(VecAXPY(_hc_sys_h_rhs, 1.0, _hc_added_heat_rhs));

    // Use system to solve for and populate enthalpy
    LibmeshPetscCall(this->solveAndPopulateEnthalpy(
        _hc_sys_h_mat, _hc_sys_h_rhs, first_node, last_node, "h_sys_"));
  }
}
