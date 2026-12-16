//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#include "DataIO.h"
#include "MFEMProblemData.h"

namespace
{
void
storeVector(std::ostream & stream, const mfem::Vector & vector, void * context)
{
  const auto size = vector.Size();
  dataStore(stream, size, context);

  const auto * values = vector.HostRead();
  for (const auto i : make_range(size))
  {
    auto value = values[i];
    dataStore(stream, value, context);
  }
}

void
loadVector(std::istream & stream, mfem::Vector & vector, void * context)
{
  int size = 0;
  dataLoad(stream, size, context);
  mooseAssert(size == vector.Size(), "MFEM restartable vector size mismatch during restore.");

  auto * values = vector.HostWrite();
  for (const auto i : make_range(size))
    dataLoad(stream, values[i], context);
}
}

template <>
void
dataStore(std::ostream & stream, Moose::MFEM::SolutionState & /*state*/, void * context)
{
  auto * const data = static_cast<MFEMProblemData *>(context);

  auto num_gridfunctions = data->gridfunctions.size();
  dataStore(stream, num_gridfunctions, context);
  for (const auto & [name, gridfunction] : data->gridfunctions)
  {
    auto stored_name = name;
    dataStore(stream, stored_name, context);
    storeVector(stream, *gridfunction, context);
  }

  auto num_complex_gridfunctions = data->cmplx_gridfunctions.size();
  dataStore(stream, num_complex_gridfunctions, context);
  for (const auto & [name, gridfunction] : data->cmplx_gridfunctions)
  {
    auto stored_name = name;
    dataStore(stream, stored_name, context);
    storeVector(stream, gridfunction->real(), context);
    storeVector(stream, gridfunction->imag(), context);
  }

  // Each rank stores its own copy of the replicated global scalar variable values
  auto num_global_scalar_variables = data->global_scalar_variables.size();
  dataStore(stream, num_global_scalar_variables, context);
  for (const auto & [name, value] : data->global_scalar_variables)
  {
    auto stored_name = name;
    dataStore(stream, stored_name, context);
    storeVector(stream, *value, context);
  }
}

template <>
void
dataLoad(std::istream & stream, Moose::MFEM::SolutionState & /*state*/, void * context)
{
  auto * const data = static_cast<MFEMProblemData *>(context);

  int num_gridfunctions = 0;
  dataLoad(stream, num_gridfunctions, context);
  for ([[maybe_unused]] const auto i : make_range(num_gridfunctions))
  {
    std::string name;
    dataLoad(stream, name, context);
    auto & gf = data->gridfunctions.GetRef(name);
    loadVector(stream, gf, context);
  }

  int num_complex_gridfunctions = 0;
  dataLoad(stream, num_complex_gridfunctions, context);
  for ([[maybe_unused]] const auto i : make_range(num_complex_gridfunctions))
  {
    std::string name;
    dataLoad(stream, name, context);
    auto & gf = data->cmplx_gridfunctions.GetRef(name);
    loadVector(stream, gf.real(), context);
    loadVector(stream, gf.imag(), context);
  }

  int num_global_scalar_variables = 0;
  dataLoad(stream, num_global_scalar_variables, context);
  for ([[maybe_unused]] const auto i : make_range(num_global_scalar_variables))
  {
    std::string name;
    dataLoad(stream, name, context);
    loadVector(stream, data->global_scalar_variables.GetRef(name), context);
  }
}

#endif
