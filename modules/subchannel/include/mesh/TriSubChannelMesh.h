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

#include <map>
#include <array>
#include <vector>
#include <memory>  // std::unique_ptr
#include <utility> // std::pair

/**
 * Connectivity of one assembly of a triangular-lattice subchannel mesh
 */
struct TriAssemblyData : SCMAssemblyData
{
  /**
   * Pointers to the subchannel and pin node arrays of the assembly, indexed [index][axial level],
   * so a core mesh generator can point every entry at its copy of the node
   */
  std::array<std::vector<std::vector<Node *>> *, 2> nodeArrays() { return {&nodes, &pin_nodes}; }

  /// subchannel nodes, indexed by channel and then by axial level
  std::vector<std::vector<Node *>> nodes;
  /// pin nodes, indexed by pin and then by axial level
  std::vector<std::vector<Node *>> pin_nodes;
  /// stores the channel pairs for each gap
  std::vector<std::pair<unsigned int, unsigned int>> gap_to_chan_map;
  /// stores the fuel pins belonging to each gap
  std::vector<std::pair<unsigned int, unsigned int>> gap_to_pin_map;
  /// stores the gaps that forms each subchannel
  std::vector<std::vector<unsigned int>> chan_to_gap_map;
  /// Defines the global cross-flow direction -1 or 1 for each subchannel and
  /// for all gaps that are belonging to the corresponding subchannel.
  /// Given a subchannel and a gap, if the neighbor subchannel index belonging to the same gap is
  /// lower, set it to -1, otherwise set it to 1.
  std::vector<std::vector<Real>> sign_id_crossflow_map;
  /// gap size
  std::vector<std::vector<Real>> gij_map;
  /// stores the fuel pins belonging to each subchannel
  std::vector<std::vector<unsigned int>> chan_to_pin_map;
  /// sweeping flow model gap pairs per channel to specify directional edge flow
  std::vector<std::pair<unsigned int, unsigned int>> gap_pairs_sf;
  /// sweeping flow model channel pairs to specify directional edge flow
  std::vector<std::pair<unsigned int, unsigned int>> chan_pairs_sf;
  /// channel indices corresponding to a given pin index
  std::vector<std::vector<unsigned int>> pin_to_chan_map;
  /// number of fuel-pin rings, counting the center pin as the first ring
  unsigned int n_rings;
  /// number of subchannels
  unsigned int n_channels;
  /// the distance between flat surfaces of the duct facing each other
  Real flat_to_flat;
  /// wire diameter
  Real dwire;
  /// wire lead length
  Real hwire;
  /// the gap thickness between the duct and peripheral fuel pins
  Real duct_to_pin_gap;
  /// x,y coordinates of the fuel pins
  std::vector<Point> pin_position;
  /// fuel pins that are belonging to each ring
  std::vector<std::vector<Real>> pins_in_rings;
  /// number of fuel pins
  unsigned int npins;
  /// number of gaps
  unsigned int n_gaps;
  /// subchannel type
  std::vector<EChannelType> subch_type;
  /// gap type
  std::vector<EChannelType> gap_type;
};

/**
 * Mesh class for triangular, edge and corner subchannels for hexagonal lattice fuel assemblies.
 * The mesh holds one or more assemblies; a single assembly is assembly 0.
 */
class TriSubChannelMesh : public SubChannelMesh
{
public:
  TriSubChannelMesh(const InputParameters & parameters);
  TriSubChannelMesh(const TriSubChannelMesh & other_mesh);

  std::unique_ptr<MooseMesh> safeClone() const override;

  unsigned int getNumAssemblies() const override { return _assemblies.size(); }

  const SCMAssemblyData & assemblyData(unsigned int assembly) const override
  {
    return _assemblies[assembly];
  }
  SCMAssemblyData & assemblyData(unsigned int assembly) override { return _assemblies[assembly]; }

  /// Store the record of assembly \p assembly, adding assemblies as needed
  void setAssembly(unsigned int assembly, const TriAssemblyData & data)
  {
    if (assembly >= _assemblies.size())
      _assemblies.resize(assembly + 1);
    _assemblies[assembly] = data;
  }
  void buildMesh() override;

  /**
   * Compute undeformed bundle-average inlet hydraulic quantities from generated mesh geometry
   */
  void computeAssemblyHydraulicParameters(unsigned int assembly);

  Real getSubchannelFlowArea(unsigned int i_chan, Real z, unsigned int assembly) const override;
  Real getSubchannelWettedPerimeter(unsigned int i_chan, unsigned int assembly) const override;

  unsigned int getNumOfPins(unsigned int assembly) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].npins : 0;
  }

  Node * getPinNode(unsigned int i_pin, unsigned int iz, unsigned int assembly) const override;

  /**
   * Return the the gap thickness between the duct and peripheral fuel pins
   */
  const Real & getDuctToPinGap(unsigned int assembly) const
  {
    return _assemblies[assembly].duct_to_pin_gap;
  }

  /**
   * Return the number of fuel-pin rings, counting the center pin as the first ring
   */
  const unsigned int & getNumOfRings(unsigned int assembly) const
  {
    return _assemblies[assembly].n_rings;
  }

  /**
   * Return Pin index given subchannel index and local neighbor index
   */
  const unsigned int & getPinIndex(const unsigned int channel_idx, const unsigned int neighbor_idx)
  {
    return _assemblies[0].chan_to_pin_map[channel_idx][neighbor_idx];
  }

  /**
   * Return wire diameter
   */
  const Real & getWireDiameter(unsigned int assembly) const { return _assemblies[assembly].dwire; }

  /**
   * Return flat to flat [m]
   */
  const Real & getFlatToFlat(unsigned int assembly) const
  {
    return _assemblies[assembly].flat_to_flat;
  }

  /**
   * Return the wire lead length
   */
  const Real & getWireLeadLength(unsigned int assembly) const
  {
    return _assemblies[assembly].hwire;
  }

  Node * getChannelNode(unsigned int i_chan, unsigned int iz, unsigned int assembly) const override;

  unsigned int getNumOfChannels(unsigned int assembly) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].n_channels : 0;
  }

  unsigned int getNumOfGapsPerLayer(unsigned int assembly) const override
  {
    return processor_id() == 0 ? _assemblies[assembly].n_gaps : 0;
  }

  const std::pair<unsigned int, unsigned int> & getGapChannels(unsigned int i_gap,
                                                               unsigned int assembly) const override
  {
    return _assemblies[assembly].gap_to_chan_map[i_gap];
  }

  const std::pair<unsigned int, unsigned int> & getGapPins(unsigned int i_gap,
                                                           unsigned int assembly) const override
  {
    return _assemblies[assembly].gap_to_pin_map[i_gap];
  }

  const std::vector<unsigned int> & getChannelGaps(unsigned int i_chan,
                                                   unsigned int assembly) const override
  {
    return _assemblies[assembly].chan_to_gap_map[i_chan];
  }

  const Real &
  getCrossflowSign(unsigned int i_chan, unsigned int i_local, unsigned int assembly) const override
  {
    return _assemblies[assembly].sign_id_crossflow_map[i_chan][i_local];
  }

  unsigned int getSubchannelIndexFromPoint(const Point & p, unsigned int assembly) const override;
  unsigned int channelIndex(const Point & point, unsigned int assembly) const override;

  EChannelType getSubchannelType(unsigned int index, unsigned int assembly) const override
  {
    return _assemblies[assembly].subch_type[index];
  }

  Real getGapWidth(unsigned int axial_index,
                   unsigned int gap_index,
                   unsigned int assembly) const override
  {
    return _assemblies[assembly].gij_map[axial_index][gap_index];
  }

  /**
   * Set the gap width for a given axial cell and gap index
   */
  void setGapWidth(unsigned int axial_index,
                   unsigned int gap_index,
                   Real gap_width,
                   unsigned int assembly)
  {
    _assemblies[assembly].gij_map[axial_index][gap_index] = gap_width;
  }

  const std::pair<unsigned int, unsigned int> & getSweepFlowGaps(unsigned int i_chan,
                                                                 unsigned int assembly) const
  {
    return _assemblies[assembly].gap_pairs_sf[i_chan];
  }

  const std::pair<unsigned int, unsigned int> & getSweepFlowChans(unsigned int i_chan,
                                                                  unsigned int assembly) const
  {
    return _assemblies[assembly].chan_pairs_sf[i_chan];
  }

  const std::vector<unsigned int> & getPinChannels(unsigned int i_pin,
                                                   unsigned int assembly) const override
  {
    return _assemblies[assembly].pin_to_chan_map[i_pin];
  }

  const std::vector<unsigned int> & getChannelPins(unsigned int i_chan,
                                                   unsigned int assembly) const override
  {
    return _assemblies[assembly].chan_to_pin_map[i_chan];
  }

  unsigned int getPinIndexFromPoint(const Point & p, unsigned int assembly) const override;
  unsigned int pinIndex(const Point & p, unsigned int assembly) const override;

protected:
  /// Connectivity of each assembly, indexed by assembly
  std::vector<TriAssemblyData> _assemblies;

public:
  static InputParameters validParams();

  /**
   * Compute the connectivity, pin and subchannel positions, and crossflow signs of an assembly
   * from the lattice and geometry parameters already set in \p data
   */
  static void buildAssembly(TriAssemblyData & data);

  /**
   * Calculates and stores the pin positions/centers for a hexagonal assembly
   * containing the given number of rings in a triangular/alternating row grid
   * spaced 'pitch' apart. The points are generated such that the duct is
   * centered at the given center point.
   */
  static void
  pinPositions(std::vector<Point> & positions, unsigned int nrings, Real pitch, Point center);

  friend class SCMTriAssemblyMeshGenerator;
  friend class SCMTriDuctMeshGenerator;
  friend class SCMTriVisualizationAssemblyMeshGenerator;

  /// number of corners in the duct x-sec
  static const unsigned int N_CORNERS = 6;
};
