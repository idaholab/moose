//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "SubChannelMesh.h"
#include "SubChannelEnums.h"

#include <map>
#include <array>
#include <vector>
#include <memory>  // for unique_ptr
#include <utility> // for std::pair

/**
 * Connectivity of one assembly of a square-lattice subchannel mesh
 */
struct QuadAssemblyData : SCMAssemblyData
{
  /// The node tables of the assembly, which hold nodes of the mesh
  std::array<std::vector<std::vector<Node *>> *, 3> nodeTables()
  {
    return {&nodes, &pin_nodes, &gapnodes};
  }

  /// vector of subchannel nodes
  std::vector<std::vector<Node *>> nodes;
  /// vector of fuel pin nodes
  std::vector<std::vector<Node *>> pin_nodes;
  /// vector of gap (interface between pairs of neighboring subchannels) nodes
  std::vector<std::vector<Node *>> gapnodes;
  /// map relating gap index to subchannel index
  std::vector<std::pair<unsigned int, unsigned int>> gap_to_chan_map;
  /// map relating gap index to fuel pin index
  std::vector<std::pair<unsigned int, unsigned int>> gap_to_pin_map;
  /// map relating subchannel index to gap index
  std::vector<std::vector<unsigned int>> chan_to_gap_map;
  /// map relating subchannel index to fuel pin index
  std::vector<std::vector<unsigned int>> chan_to_pin_map;
  /// map relating fuel pin index to subchannel index
  std::vector<std::vector<unsigned int>> pin_to_chan_map;
  /// Matrix used to give local sign to crossflow quantities
  std::vector<std::vector<double>> sign_id_crossflow_map;
  /// Vector to store gap size
  std::vector<std::vector<Real>> gij_map;
  /// number of subchannels in the x direction
  unsigned int nx;
  /// number of subchannels in the y direction
  unsigned int ny;
  /// number of subchannels in total
  unsigned int n_channels;
  /// Number of gaps per layer
  unsigned int n_gaps;
  /// Number of pins
  unsigned int n_pins;
  /**
   * The side gap, not to be confused with the gap between pins, this refers to the gap
   * next to the duct or else the distance between the subchannel centroid to the duct wall.
   * Edge Pitch W = (pitch/2 - pin_diameter/2 + gap) [m]
   */
  Real side_gap;
  /// Subchannel type
  std::vector<EChannelType> subch_type;
};

/**
 * Creates the mesh of subchannels in a quadrilateral lattice.
 */
class QuadSubChannelMesh : public SubChannelMesh
{
public:
  QuadSubChannelMesh(const InputParameters & parameters);
  QuadSubChannelMesh(const QuadSubChannelMesh & other_mesh);

  std::unique_ptr<MooseMesh> safeClone() const override;

  const SCMAssemblyData & assemblyData(unsigned int assembly) const override
  {
    return _assemblies[assembly];
  }
  SCMAssemblyData & assemblyData(unsigned int assembly) override { return _assemblies[assembly]; }

  /// Store the record of assembly \p assembly, adding assemblies as needed
  void setAssembly(unsigned int assembly, const QuadAssemblyData & data)
  {
    if (assembly >= _assemblies.size())
      _assemblies.resize(assembly + 1);
    _assemblies[assembly] = data;
  }
  void buildMesh() override;

  /**
   * Compute undeformed bundle-average inlet hydraulic quantities from generated mesh geometry
   */
  void computeAssemblyHydraulicParameters(unsigned int assembly = 0);

  Real getSubchannelFlowArea(unsigned int i_chan, Real z, unsigned int assembly = 0) const override;
  Real getSubchannelWettedPerimeter(unsigned int i_chan, unsigned int assembly = 0) const override;

  Node *
  getChannelNode(unsigned int i_chan, unsigned int iz, unsigned int assembly = 0) const override;

  Node * getPinNode(unsigned int i_pin, unsigned int iz, unsigned int assembly = 0) const override;

  unsigned int getNumOfChannels(unsigned int assembly = 0) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].n_channels : 0;
  }
  unsigned int getNumOfGapsPerLayer(unsigned int assembly = 0) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].n_gaps : 0;
  }
  unsigned int getNumOfPins(unsigned int assembly = 0) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].n_pins : 0;
  }

  const std::pair<unsigned int, unsigned int> &
  getGapChannels(unsigned int i_gap, unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].gap_to_chan_map[i_gap];
  }
  const std::pair<unsigned int, unsigned int> & getGapPins(unsigned int i_gap,
                                                           unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].gap_to_pin_map[i_gap];
  }
  const std::vector<unsigned int> & getChannelGaps(unsigned int i_chan,
                                                   unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].chan_to_gap_map[i_chan];
  }
  const std::vector<unsigned int> & getPinChannels(unsigned int i_pin,
                                                   unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].pin_to_chan_map[i_pin];
  }
  const std::vector<unsigned int> & getChannelPins(unsigned int i_chan,
                                                   unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].chan_to_pin_map[i_chan];
  }
  const Real & getPitch(unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].pitch;
  }
  const Real & getCrossflowSign(unsigned int i_chan,
                                unsigned int i_local,
                                unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].sign_id_crossflow_map[i_chan][i_local];
  }

  /// Number of subchannels in the -x direction
  const unsigned int & getNx(unsigned int assembly = 0) const { return _assemblies[assembly].nx; }
  /// Number of subchannels in the -y direction
  const unsigned int & getNy(unsigned int assembly = 0) const { return _assemblies[assembly].ny; }

  /**
   * Returns the side gap, not to be confused with the gap between pins, this refers to the gap
   * next to the duct. Edge Pitch W = (pitch/2 - pin_diameter/2 + gap) [m]
   */
  const Real & getSideGap(unsigned int assembly = 0) const
  {
    return _assemblies[assembly].side_gap;
  }

  unsigned int getSubchannelIndexFromPoint(const Point & p,
                                           unsigned int assembly = 0) const override;
  unsigned int channelIndex(const Point & point, unsigned int assembly = 0) const override;

  unsigned int getPinIndexFromPoint(const Point & p, unsigned int assembly = 0) const override;
  unsigned int pinIndex(const Point & p, unsigned int assembly = 0) const override;

  EChannelType getSubchannelType(unsigned int index, unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].subch_type[index];
  }

  Real getGapWidth(unsigned int axial_index,
                   unsigned int gap_index,
                   unsigned int assembly = 0) const override
  {
    return _assemblies[assembly].gij_map[axial_index][gap_index];
  }

  /**
   * Set the gap width for a given axial cell and gap index
   */
  void setGapWidth(unsigned int axial_index,
                   unsigned int gap_index,
                   Real gap_width,
                   unsigned int assembly = 0)
  {
    _assemblies[assembly].gij_map[axial_index][gap_index] = gap_width;
  }

protected:
  /// Connectivity of each assembly, indexed by assembly
  std::vector<QuadAssemblyData> _assemblies;

  /**
   * The side gap, not to be confused with the gap between pins, this refers to the gap
   * next to the duct or else the distance between the subchannel centroid to the duct wall.
   * Edge Pitch W = (pitch/2 - pin_diameter/2 + gap) [m]
   */

public:
  static InputParameters validParams();

  /**
   * Build the subchannel, gap, pin, and crossflow maps, subchannel types and positions, and axial
   * form losses of an assembly from the lattice and geometry parameters already set in \p data.
   * \p k_blockage holds the form loss of each blocked subchannel.
   */
  static void buildAssembly(QuadAssemblyData & data, const std::vector<Real> & k_blockage);

  /**
   * Generate pin centers
   *
   * @param nx number of channels in x-direction (must be more than 1)
   * @param ny number of channels in y-direction (must be more than 1)
   * @param elev elevation in z-direction
   * @param pin_centers Positions in 3D space of pin centers
   */
  static void generatePinCenters(
      unsigned int nx, unsigned int ny, Real pitch, Real elev, std::vector<Point> & pin_centers);

  friend class SCMQuadAssemblyMeshGenerator;
};
