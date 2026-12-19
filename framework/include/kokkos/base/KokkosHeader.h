//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#ifndef MOOSE_KOKKOS_SCOPE
#error Kokkos header was included in a source file which is not in the Kokkos compilation scope
#endif

// NVCC invokes compile error due to conflicting built-in and PETSc complex operators
// so this preprocessor should be defined
#define PETSC_SKIP_CXX_COMPLEX_FIX 1

// Kokkos headers
#include "Kokkos_Core.hpp"
#include "Kokkos_StdAlgorithms.hpp"

// libMesh uses an old Boost library and causes a build error due to an outdated CUDA
// preprocessor which should be manually undefined after including CUDA runtime header
#undef __CUDACC_VER__

// MOOSE includes
#include "MooseError.h"
#include "MooseUtils.h"
#include "MooseConfig.h"

// Architecture-dependent execution spaces
#ifdef MOOSE_ENABLE_KOKKOS_GPU
/// GPU builds use the host/device macros provided by Kokkos, so there is no flag to set
#define KOKKOS_ENTER_DEVICE_REGION()
#ifdef KOKKOS_ENABLE_CUDA
#define MemSpace ::Kokkos::CudaSpace
#define ExecSpace ::Kokkos::Cuda
#define KOKKOS_VIRTUAL virtual
#define KOKKOS_OVERRIDE override
#endif
#ifdef KOKKOS_ENABLE_HIP
#define MemSpace ::Kokkos::HIPSpace
#define ExecSpace ::Kokkos::HIP
#define KOKKOS_VIRTUAL virtual
#define KOKKOS_OVERRIDE override
#endif
#ifdef KOKKOS_ENABLE_SYCL
#define MemSpace ::Kokkos::SYCLDeviceUSMSpace
#define ExecSpace ::Kokkos::SYCL
#define KOKKOS_VIRTUAL
#define KOKKOS_OVERRIDE
#endif
#else
#define MemSpace ::Kokkos::HostSpace
#define ExecSpace ::Kokkos::OpenMP
#undef KOKKOS_FUNCTION
#define KOKKOS_FUNCTION
#undef KOKKOS_INLINE_FUNCTION
#define KOKKOS_INLINE_FUNCTION inline
#define KOKKOS_VIRTUAL virtual
#define KOKKOS_OVERRIDE override

namespace Moose::Kokkos
{
/**
 * Whether the calling thread runs inside the body of a Kokkos parallel dispatch. Querying the
 * OpenMP runtime (omp_get_level()) on every array access is expensive, so each dispatch body sets
 * this flag for its duration. It stays false while Kokkos copies the functor on the host, which
 * must take the host branches.
 */
inline thread_local bool t_in_device_region = false;

/**
 * Sets the device-region flag of the calling thread for the lifetime of a dispatch body
 */
struct DeviceRegionScope
{
  DeviceRegionScope() { t_in_device_region = true; }
  ~DeviceRegionScope() { t_in_device_region = false; }
};
} // namespace Moose::Kokkos

#undef KOKKOS_IF_ON_HOST
#define KOKKOS_IF_ON_HOST(code)                                                                    \
  if (!::Moose::Kokkos::t_in_device_region)                                                        \
  {                                                                                                \
    code                                                                                           \
  }
#undef KOKKOS_IF_ON_DEVICE
#define KOKKOS_IF_ON_DEVICE(code)                                                                  \
  if (::Moose::Kokkos::t_in_device_region)                                                         \
  {                                                                                                \
    code                                                                                           \
  }
/// To be placed at the start of every device body
#define KOKKOS_ENTER_DEVICE_REGION() ::Moose::Kokkos::DeviceRegionScope _device_region_scope
#endif

namespace Moose::Kokkos
{
/**
 * Maximum tag ID
 */
constexpr unsigned int MAX_TAG = 30;
/**
 * Maximum number of DOFs to cache during residual and Jacobian computation
 */
constexpr unsigned int MAX_CACHED_DOF = 30;
} // namespace Moose::Kokkos
