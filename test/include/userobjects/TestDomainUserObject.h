//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "DomainUserObject.h"

#include <optional>

/**
 * General-purpose DomainUserObject for testing execution restrictions and material
 * reinitialization behavior by counting callback invocations.
 */
class TestDomainUserObject : public DomainUserObject
{
public:
  static InputParameters validParams();

  TestDomainUserObject(const InputParameters & parameters);

  void initialize() override;
  void executeOnElement() override;
  void executeOnBoundary() override;
  void executeOnInternalSide() override;
  void executeOnExternalSide(const Elem * elem, unsigned int side) override;
  void executeOnInterface() override;
  void finalize() override;
  void threadJoin(const UserObject & y) override;
  bool executesOnInternalSides() const override;

private:
  /// Verify that an observed callback count matches the expected parameter when provided
  void checkCallCount(const std::string & param_name,
                      const std::string & callback_name,
                      unsigned int actual_calls) const;

  /// Optional override for DomainUserObject::executesOnInternalSides()
  const std::optional<bool> _executes_on_internal_sides;

  /// Callback invocation counts accumulated across elements and sides
  unsigned int _num_element_calls;
  unsigned int _num_boundary_calls;
  unsigned int _num_internal_side_calls;
  unsigned int _num_external_side_calls;
  unsigned int _num_interface_calls;
};
