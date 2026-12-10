//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include <vector>
#include <utility> // std::pair
#include <map>

#include "MooseMesh.h"
#include "SubChannelEnums.h"

/**
 * Geometry characteristics shared by the assembly data of all subchannel meshes
 */
struct SCMAssemblyData
{
  /// unheated length of the fuel Pin at the entry of the assembly
  Real unheated_length_entry;
  /// heated length of the fuel Pin
  Real heated_length;
  /// unheated length of the fuel Pin at the exit of the assembly
  Real unheated_length_exit;
  /// axial location of nodes
  std::vector<Real> z_grid;
  /// axial form loss coefficient per computational cell
  std::vector<std::vector<Real>> k_grid;
  /// axial location of the spacers
  std::vector<Real> spacer_z;
  /// form loss coefficient of the spacers
  std::vector<Real> spacer_k;
  /// axial location of blockage (inlet, outlet) [m]
  std::vector<Real> z_blockage;
  /// index of subchannels affected by blockage
  std::vector<unsigned int> index_blockage;
  /// area reduction of subchannels affected by blockage
  std::vector<Real> reduction_blockage;
  /// Lateral form loss coefficient
  Real kij = 0.0;
  /// Distance between the neighbor fuel pins, pitch
  Real pitch;
  /// fuel Pin diameter
  Real pin_diameter;
  /// Undeformed bundle inlet flow area
  Real assembly_flow_area = 0.0;
  /// Undeformed bundle inlet wetted perimeter
  Real assembly_wetted_perimeter = 0.0;
  /// Undeformed bundle-average hydraulic diameter
  Real assembly_hydraulic_diameter = 0.0;
  /// number of axial cells
  unsigned int n_cells;
  /// x,y coordinates of the subchannel centroids
  std::vector<std::vector<Real>> subchannel_position;
  /// Undeformed distance between the centers of the two subchannels of each gap
  std::vector<Real> gap_center_distance;
  /// center of the assembly in the mesh; the positions above are relative to it
  Point center;
  /// nodes of the duct mesh that surrounds the assembly; empty without a duct mesh
  std::vector<Node *> duct_nodes;
};

/**
 * Base class for subchannel meshes
 */
class SubChannelMesh : public MooseMesh
{
public:
  SubChannelMesh(const InputParameters & parameters);
  SubChannelMesh(const SubChannelMesh & other_mesh);

  /// Number of assemblies the mesh holds: one for an assembly, one per placed assembly for a core
  virtual unsigned int getNumAssemblies() const = 0;

  /// Per-assembly data of the given assembly
  virtual const SCMAssemblyData & assemblyData(unsigned int assembly) const = 0;
  virtual SCMAssemblyData & assemblyData(unsigned int assembly) = 0;

  /**
   * The rank that owns an assembly: the owner of its first channel inlet node. An SCM
   * partitioner keeps all elements of an assembly on one rank, so this rank holds every degree of
   * freedom of the assembly.
   */
  processor_id_type assemblyProcessorId(unsigned int assembly) const
  {
    return getChannelNode(0, 0, assembly)->processor_id();
  }

  /// Whether this rank owns an assembly and so holds its solution
  bool ownsAssembly(unsigned int assembly) const
  {
    return assemblyProcessorId(assembly) == processor_id();
  }

  /**
   * Get axial location of layers
   */
  virtual const std::vector<Real> & getZGrid(unsigned int assembly) const
  {
    return assemblyData(assembly).z_grid;
  }

  /**
   * Get axial index of point
   */
  virtual unsigned int getZIndex(const Point & point, unsigned int assembly) const;

  /**
   * Get the axial cell of an assembly containing height z and the linear interpolation weight
   * within it.
   * Heights outside the mesh are clamped to the inlet or outlet. Valid on every processor.
   * @return pair of the cell index iz and the weight w in [0, 1], such that a nodal value at z is
   * (1 - w) * v(iz) + w * v(iz + 1)
   */
  std::pair<unsigned int, Real> getAxialInterpolation(Real z, unsigned int assembly) const;

  /**
   * Get axial cell location and value of loss coefficient
   */
  virtual const std::vector<std::vector<Real>> & getKGrid(unsigned int assembly) const
  {
    return assemblyData(assembly).k_grid;
  }

  /**
   * Get axial location of blockage (in,out) [m]
   */
  virtual const std::vector<Real> & getZBlockage(unsigned int assembly) const
  {
    return assemblyData(assembly).z_blockage;
  }

  /**
   * Get index of blocked subchannels
   */
  virtual const std::vector<unsigned int> & getIndexBlockage(unsigned int assembly) const
  {
    return assemblyData(assembly).index_blockage;
  }

  /**
   * Get area reduction of blocked subchannels
   */
  virtual const std::vector<Real> & getReductionBlockage(unsigned int assembly) const
  {
    return assemblyData(assembly).reduction_blockage;
  }

  /**
   * Return lateral loss coefficient
   */
  virtual const Real & getKij(unsigned int assembly) const { return assemblyData(assembly).kij; }

  /**
   * Return the number of axial cells
   */
  virtual unsigned int getNumOfAxialCells(unsigned int assembly) const
  {
    return assemblyData(assembly).n_cells;
  }

  /**
   * Get the subchannel mesh node for a given channel index, elevation index, and assembly index.
   * A single assembly is assembly 0.
   */
  virtual Node *
  getChannelNode(unsigned int i_chan, unsigned int iz, unsigned int assembly) const = 0;

  /**
   * Get the pin mesh node for a given pin index, elevation index, and assembly index. A single
   * assembly is assembly 0.
   */
  virtual Node * getPinNode(unsigned int i_pin, unsigned int iz, unsigned int assembly) const = 0;

  /**
   * Function that gets the channel node from the duct node
   */
  Node * getChannelNodeFromDuct(Node * duct_node) const;

  /**
   * Function that gets the duct node from the channel node
   */
  Node * getDuctNodeFromChannel(Node * channel_node) const;

  /**
   * Return the number of channels per layer
   */
  virtual unsigned int getNumOfChannels(unsigned int assembly) const = 0;

  /**
   * Return if Pin Mesh exists or not
   */
  bool pinMeshExist() const { return _pin_mesh_exist; }

  /**
   * Return if Duct Mesh exists or not
   */
  bool ductMeshExist() const { return _duct_mesh_exist; }

  /**
   * Whether an assembly has a duct mesh; a core may mix ducted and unducted assemblies
   */
  bool ductMeshExist(unsigned int assembly) const { return !getDuctNodes(assembly).empty(); }

  /**
   * Return the number of gaps per layer
   */
  virtual unsigned int getNumOfGapsPerLayer(unsigned int assembly) const = 0;

  /**
   * Return the number of pins
   */
  virtual unsigned int getNumOfPins(unsigned int assembly) const = 0;

  /**
   * Return a pair of subchannel indices for a given gap index
   */
  virtual const std::pair<unsigned int, unsigned int> &
  getGapChannels(unsigned int i_gap, unsigned int assembly) const = 0;

  /**
   * Return a pair of pin indices for a given gap index
   */
  virtual const std::pair<unsigned int, unsigned int> & getGapPins(unsigned int i_gap,
                                                                   unsigned int assembly) const = 0;

  /**
   * Return a vector of gap indices for a given channel index
   */
  virtual const std::vector<unsigned int> & getChannelGaps(unsigned int i_chan,
                                                           unsigned int assembly) const = 0;

  /**
   * Return a vector of channel indices for a given Pin index
   */
  virtual const std::vector<unsigned int> & getPinChannels(unsigned int i_pin,
                                                           unsigned int assembly) const = 0;

  /**
   * Return a vector of pin indices for a given channel index
   */
  virtual const std::vector<unsigned int> & getChannelPins(unsigned int i_chan,
                                                           unsigned int assembly) const = 0;

  /**
   * Return the undeformed distance between the centers of the two subchannels of a gap
   */
  Real getGapCenterDistance(unsigned int i_gap, unsigned int assembly) const
  {
    return assemblyData(assembly).gap_center_distance[i_gap];
  }

  /**
   * Compute the distance between the centers of the two subchannels of each gap from the
   * subchannel positions
   */
  void computeGapCenterDistances(unsigned int assembly);

  /**
   * Return the undeformed pitch between 2 subchannels
   */
  virtual const Real & getPitch(unsigned int assembly) const
  {
    return assemblyData(assembly).pitch;
  }

  /**
   * Return undeformed Pin diameter
   */
  virtual const Real & getPinDiameter(unsigned int assembly) const
  {
    return assemblyData(assembly).pin_diameter;
  }

  /**
   * Return undeformed bundle inlet flow area
   */
  Real getAssemblyFlowArea(unsigned int assembly) const
  {
    return assemblyData(assembly).assembly_flow_area;
  }

  /**
   * Return undeformed bundle inlet wetted perimeter
   */
  Real getAssemblyWettedPerimeter(unsigned int assembly) const
  {
    return assemblyData(assembly).assembly_wetted_perimeter;
  }

  /**
   * Return undeformed bundle-average hydraulic diameter
   */
  Real getAssemblyHydraulicDiameter(unsigned int assembly) const
  {
    return assemblyData(assembly).assembly_hydraulic_diameter;
  }

  /**
   * Return undeformed flow area for a subchannel at an axial location, including any blockage
   * reduction
   */
  virtual Real getSubchannelFlowArea(unsigned int i_chan, Real z, unsigned int assembly) const = 0;

  /**
   * Return undeformed wetted perimeter for a subchannel
   */
  virtual Real getSubchannelWettedPerimeter(unsigned int i_chan, unsigned int assembly) const = 0;

  /**
   * Return a sign for the crossflow given a subchannel index and local neighbor index
   */
  virtual const Real &
  getCrossflowSign(unsigned int i_chan, unsigned int i_local, unsigned int assembly) const = 0;

  /**
   * Return unheated length at entry
   */
  virtual const Real & getHeatedLengthEntry(unsigned int assembly) const
  {
    return assemblyData(assembly).unheated_length_entry;
  }

  /**
   * Return heated length
   */
  virtual const Real & getHeatedLength(unsigned int assembly) const
  {
    return assemblyData(assembly).heated_length;
  }

  /**
   * Return unheated length at exit
   */
  virtual const Real & getHeatedLengthExit(unsigned int assembly) const
  {
    return assemblyData(assembly).unheated_length_exit;
  }

  /**
   * Return a subchannel index for a given physical point `p`
   */
  virtual unsigned int getSubchannelIndexFromPoint(const Point & p,
                                                   unsigned int assembly) const = 0;

  virtual unsigned int channelIndex(const Point & point, unsigned int assembly) const = 0;

  /**
   * Return a pin index for a given physical point `p`
   */
  virtual unsigned int getPinIndexFromPoint(const Point & p, unsigned int assembly) const = 0;

  virtual unsigned int pinIndex(const Point & p, unsigned int assembly) const = 0;

  /**
   * Return the type of the subchannel for given subchannel index
   */
  virtual EChannelType getSubchannelType(unsigned int index, unsigned int assembly) const = 0;

  /**
   * Return gap width for a given gap index
   */
  virtual Real
  getGapWidth(unsigned int axial_index, unsigned int gap_index, unsigned int assembly) const = 0;

  /**
   * Function that returns the vector with the duct nodes
   *
   */
  const std::vector<Node *> & getDuctNodes(unsigned int assembly) const
  {
    return assemblyData(assembly).duct_nodes;
  }

  /**
   * Function that sets the duct nodes of an assembly and adds them to the channel-to-duct maps,
   * which hold the duct nodes of every assembly
   */
  void setChannelToDuctMaps(const std::vector<Node *> & duct_nodes, unsigned int assembly);

  /// Remove the duct nodes of every assembly from the channel-to-duct maps
  void clearChannelToDuctMaps();

  bool _pin_mesh_exist = false;
  bool _duct_mesh_exist = false;

protected:
  /// Maps between channel nodes and duct nodes
  std::map<Node *, Node *> _chan_to_duct_node_map;
  std::map<Node *, Node *> _duct_node_to_chan_map;

public:
  static InputParameters validParams();

  /**
   * Generate the spacing in z-direction using heated and unteaded lengths
   */
  static void generateZGrid(Real unheated_length_entry,
                            Real heated_length,
                            Real unheated_length_exit,
                            unsigned int n_cells,
                            std::vector<Real> & z_grid);

  friend class SCMQuadAssemblyMeshGenerator;
};
