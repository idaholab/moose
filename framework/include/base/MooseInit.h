//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Moose.h"
#include <optional>

// libMesh
#include "libmesh/libmesh.h"

/**
 * Initialize GPU runtime
 */
class MooseDeviceInit
{
public:
  MooseDeviceInit();

  /// Device ID assigned to this process, if an accelerator is available.
  static std::optional<int> deviceID();
};

/**
 * Initialization object for any MOOSE-based application
 *
 * This object must be created in the main() of any MOOSE-based application so
 * everything is properly initialized and finalized.
 */
class MooseInit : public MooseDeviceInit, public libMesh::LibMeshInit
{
public:
  MooseInit(int argc, char * argv[], MPI_Comm COMM_WORLD_IN = MPI_COMM_WORLD);
  virtual ~MooseInit() = default;

#ifdef MOOSE_KOKKOS_ENABLED
private:
  void initKokkos();
#endif
};
