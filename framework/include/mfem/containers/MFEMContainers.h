//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#ifdef MOOSE_MFEM_ENABLED

#pragma once

#include "MooseError.h"
#include "libmesh/communicator.h"

#include <map>
#include <string>
#include <vector>

namespace mfem
{
class FiniteElementCollection;
class ParFiniteElementSpace;
class ParSubMesh;
class ParGridFunction;
class ParComplexGridFunction;
class ParFiniteElementSpaceHierarchy;
class Vector;
}

class MFEMKernel;
class MFEMGlobalScalarKernel;
class MFEMBoundaryCondition;
class MFEMConstraint;

namespace Moose::MFEM
{
class EquationSystem;

/// Lightweight adaptor over an std::map from strings to pointer to T
template <typename T>
class NamedFieldsMap
{
public:
  using MapType = std::map<std::string, std::shared_ptr<T>>;
  using const_iterator = typename MapType::const_iterator;

  /// Default initializer.
  NamedFieldsMap() = default;

  /// Destructor.
  ~NamedFieldsMap() { DeregisterAll(); }

  /// Construct new field with name field_name and register.
  template <class FieldType, class... FieldArgs>
  void Register(const std::string & field_name, FieldArgs &&... args)
  {
    Register(field_name, std::make_shared<FieldType>(std::forward<FieldArgs>(args)...));
  }

  /// Register association between field and field_name.
  void Register(const std::string & field_name, std::shared_ptr<T> field)
  {
    CheckFieldIsRegistrable(field_name, field.get());

    Deregister(field_name);

    _field_map[field_name] = std::move(field);
  }

  /// Unregister association between a field and the field_name.
  void Deregister(const std::string & field_name) { _field_map.erase(field_name); }

  /// Predicate to check if a field is registered with name field_name.
  [[nodiscard]] inline bool Has(const std::string & field_name) const
  {
    return FindField(field_name) != end();
  }

  /// Returns a shared pointer to the field. This is guaranteed to return a non-null shared pointer.
  [[nodiscard]] inline std::shared_ptr<T> GetShared(const std::string & field_name) const
  {
    CheckFieldIsRegistered(field_name);

    auto it = FindField(field_name);

    return EnsureFieldPointerIsNonNull(it);
  }

  /// Returns a reference to a field.
  [[nodiscard]] inline T & GetRef(const std::string & field_name) const
  {
    return *GetShared(field_name);
  }

  /// Returns a non-owning pointer to the field. This is guaranteed to return a non-null pointer.
  [[nodiscard]] inline T * Get(const std::string & field_name) const
  {
    return GetShared(field_name).get();
  }

  /// Returns a non-owning pointer to the field where TDerived is a derived class of class T.
  template <typename TDerived>
  [[nodiscard]] inline TDerived * Get(const std::string & field_name) const
  {
    auto ptr = Get(field_name);

    return EnsurePointerCastIsNonNull<TDerived>(ptr);
  }

  /// Returns a vector containing all values for supplied keys.
  [[nodiscard]] std::vector<T *> Get(const std::vector<std::string> & keys) const
  {
    std::vector<T *> values;

    for (const auto & key : keys)
    {
      values.push_back(Get(key));
    }

    values.shrink_to_fit();
    return values;
  }

  /// Returns a begin const iterator to the registered fields.
  // NOLINTNEXTLINE(readability-identifier-naming)
  [[nodiscard]] inline const_iterator begin() const { return _field_map.begin(); }

  /// Returns an end const iterator to the registered fields.
  // NOLINTNEXTLINE(readability-identifier-naming)
  [[nodiscard]] inline const_iterator end() const { return _field_map.end(); }

  /// Returns the number of elements in the map
  int size() const { return _field_map.size(); }

protected:
  /// Returns a const iterator to the field.
  [[nodiscard]] inline const_iterator FindField(const std::string & field_name) const
  {
    return _field_map.find(field_name);
  }

  /// Check that the field pointer is valid and the field has not already been registered.
  void CheckFieldIsRegistrable([[maybe_unused]] const std::string & field_name,
                               [[maybe_unused]] T * field) const
  {
    mooseAssert(field, "Cannot register NULL field with name '" + field_name + "'.");
    mooseAssert(!Has(field_name) || Get(field_name) != field,
                "The field '" + field_name + "' is already registered.");
  }

  /// Check that a field exists in the map.
  void CheckFieldIsRegistered(const std::string & field_name) const
  {
    if (!Has(field_name))
      mooseError("The field '" + field_name + "' has not been registered.");
  }

  /// Ensure that a returned shared pointer is valid.
  inline std::shared_ptr<T> EnsureFieldPointerIsNonNull(const_iterator & iterator) const
  {
    auto owned_ptr = iterator->second;
    mooseAssert(owned_ptr, "The field '" + iterator->first + "' is NULL.");
    return owned_ptr;
  }

  /// Ensure that a dynamic cast is successful.
  template <typename TDerived>
  inline TDerived * EnsurePointerCastIsNonNull(T * ptr) const
  {
    auto derived_ptr = dynamic_cast<TDerived *>(ptr);
    mooseAssert(derived_ptr, "The dynamic cast performed on the field pointer failed.");
    return derived_ptr;
  }

  /// Clear all associations between names and fields.
  void DeregisterAll() { _field_map.clear(); }

private:
  MapType _field_map{};
};

/// Values of global scalar variables, each a vector of size one, and the communicator over which
/// they are replicated
class GlobalScalarVariables : public NamedFieldsMap<mfem::Vector>
{
public:
  /// Set the communicator over which the values are replicated
  void SetComm(MPI_Comm comm) { _comm = comm; }

  /// Returns the communicator over which the values are replicated
  [[nodiscard]] MPI_Comm GetComm() const
  {
    mooseAssert(_comm != MPI_COMM_NULL,
                "The communicator of the MFEM global scalar variables has not been set.");
    return _comm;
  }

private:
  MPI_Comm _comm = MPI_COMM_NULL;
};

/// Lightweight adaptor over a std::map relating names of GridFunctions and global scalar variables
/// with the names of their time derivatives
class TimeDerivativeMap
{
public:
  using MapType = std::map<std::string, std::string>;
  using const_iterator = typename MapType::const_iterator;

  inline void addTimeDerivativeAssociation(const std::string & var_name,
                                           const std::string & time_derivative_var_name)
  {
    _field_map.emplace(var_name, time_derivative_var_name);
  }

  inline bool isTimeDerivative(const std::string & time_derivative_var_name) const
  {
    for (auto const & [map_var_name, map_time_derivative_var_name] : _field_map)
    {
      if (map_time_derivative_var_name == time_derivative_var_name)
        return true;
    }
    return false;
  }

  inline bool hasTimeDerivative(const std::string & var_name) const
  {
    return _field_map.count(var_name);
  }

  inline const std::string & getTimeDerivativeName(const std::string & var_name) const
  {
    auto it = _field_map.find(var_name);
    if (it != _field_map.end())
      return it->second;
    else
    {
      mooseError("No variable representing the time derivative of ", var_name, " found.");
      return null_str;
    }
  }

  inline const std::string & getTimeIntegralName(const std::string & time_derivative_var_name) const
  {
    for (auto const & [map_var_name, map_time_derivative_var_name] : _field_map)
    {
      if (map_time_derivative_var_name == time_derivative_var_name)
        return map_var_name;
    }
    mooseError(
        "No variable representing the time integral of ", time_derivative_var_name, " found.");
    return null_str;
  }

  inline static std::string createTimeDerivativeName(std::string_view name)
  {
    return std::string("d") + std::string(name) + std::string("_dt");
  }

private:
  MapType _field_map;
  const std::string null_str;
};

using FECollections = NamedFieldsMap<mfem::FiniteElementCollection>;
using FESpaces = NamedFieldsMap<mfem::ParFiniteElementSpace>;
using SubMeshes = NamedFieldsMap<mfem::ParSubMesh>;
using GridFunctions = NamedFieldsMap<mfem::ParGridFunction>;
using ComplexGridFunctions = NamedFieldsMap<mfem::ParComplexGridFunction>;
using FESpaceHierarchies = NamedFieldsMap<mfem::ParFiniteElementSpaceHierarchy>;
using Kernels = NamedFieldsMap<MFEMKernel>;
using GlobalScalarKernels = NamedFieldsMap<MFEMGlobalScalarKernel>;
using BoundaryConditions = NamedFieldsMap<MFEMBoundaryCondition>;
using Constraints = NamedFieldsMap<MFEMConstraint>;
using EquationSystems = NamedFieldsMap<EquationSystem>;

} // namespace Moose::MFEM

#endif
