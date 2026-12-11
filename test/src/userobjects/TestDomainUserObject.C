//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TestDomainUserObject.h"

registerMooseObject("MooseTestApp", TestDomainUserObject);

InputParameters
TestDomainUserObject::validParams()
{
  InputParameters params = DomainUserObject::validParams();
  params.addClassDescription(
      "Test DomainUserObject that counts callback invocations to verify execution restrictions.");
  params.addParam<bool>("executes_on_internal_sides",
                        "Optional override for DomainUserObject::executesOnInternalSides(). "
                        "When unset, uses the base class default.");
  params.addParam<MaterialPropertyName>(
      "mat_prop", "Optional material property to request for testing material reinitialization.");
  params.addParam<unsigned int>(
      "expected_element_calls",
      "If provided, verifies that executeOnElement is called exactly this number of times.");
  params.addParam<unsigned int>(
      "expected_boundary_calls",
      "If provided, verifies that executeOnBoundary is called exactly this number of times.");
  params.addParam<unsigned int>(
      "expected_internal_side_calls",
      "If provided, verifies that executeOnInternalSide is called exactly this number of times.");
  params.addParam<unsigned int>(
      "expected_external_side_calls",
      "If provided, verifies that executeOnExternalSide is called exactly this number of times.");
  params.addParam<unsigned int>(
      "expected_interface_calls",
      "If provided, verifies that executeOnInterface is called exactly this number of times.");
  return params;
}

TestDomainUserObject::TestDomainUserObject(const InputParameters & parameters)
  : DomainUserObject(parameters),
    _executes_on_internal_sides(
        isParamValid("executes_on_internal_sides")
            ? std::optional<bool>(getParam<bool>("executes_on_internal_sides"))
            : std::nullopt),
    _num_element_calls(0),
    _num_boundary_calls(0),
    _num_internal_side_calls(0),
    _num_external_side_calls(0),
    _num_interface_calls(0)
{
  if (isParamValid("mat_prop"))
    getMaterialProperty<Real>("mat_prop");
}

void
TestDomainUserObject::initialize()
{
  _num_element_calls = 0;
  _num_boundary_calls = 0;
  _num_internal_side_calls = 0;
  _num_external_side_calls = 0;
  _num_interface_calls = 0;
}

void
TestDomainUserObject::executeOnElement()
{
  _num_element_calls++;
}

void
TestDomainUserObject::executeOnBoundary()
{
  if (_interface_bnd_ids.count(_current_boundary_id))
    mooseError("In ",
               name(),
               ": executeOnBoundary called on interface boundary ID ",
               _current_boundary_id);

  _num_boundary_calls++;
}

void
TestDomainUserObject::executeOnInternalSide()
{
  _num_internal_side_calls++;
}

void
TestDomainUserObject::executeOnExternalSide(const Elem * /*elem*/, unsigned int /*side*/)
{
  _num_external_side_calls++;
}

void
TestDomainUserObject::executeOnInterface()
{
  if (!_interface_bnd_ids.count(_current_boundary_id))
    mooseError("In ",
               name(),
               ": executeOnInterface called with _current_boundary_id = ",
               _current_boundary_id,
               ", which is not in interface_boundaries");

  _num_interface_calls++;
}

bool
TestDomainUserObject::executesOnInternalSides() const
{
  return _executes_on_internal_sides.value_or(DomainUserObject::executesOnInternalSides());
}

void
TestDomainUserObject::checkCallCount(const std::string & param_name,
                                     const std::string & callback_name,
                                     const unsigned int actual_calls) const
{
  if (isParamValid(param_name) && actual_calls != getParam<unsigned int>(param_name))
    mooseError("In ",
               name(),
               ": expected ",
               callback_name,
               " to be called ",
               getParam<unsigned int>(param_name),
               " time(s), but it was called ",
               actual_calls,
               " time(s).");
}

void
TestDomainUserObject::finalize()
{
  gatherSum(_num_element_calls);
  gatherSum(_num_boundary_calls);
  gatherSum(_num_internal_side_calls);
  gatherSum(_num_external_side_calls);
  gatherSum(_num_interface_calls);

  checkCallCount("expected_element_calls", "executeOnElement", _num_element_calls);
  checkCallCount("expected_boundary_calls", "executeOnBoundary", _num_boundary_calls);
  checkCallCount("expected_internal_side_calls", "executeOnInternalSide", _num_internal_side_calls);
  checkCallCount("expected_external_side_calls", "executeOnExternalSide", _num_external_side_calls);
  checkCallCount("expected_interface_calls", "executeOnInterface", _num_interface_calls);
}

void
TestDomainUserObject::threadJoin(const UserObject & y)
{
  const auto & uo = dynamic_cast<const TestDomainUserObject &>(y);
  _num_element_calls += uo._num_element_calls;
  _num_boundary_calls += uo._num_boundary_calls;
  _num_internal_side_calls += uo._num_internal_side_calls;
  _num_external_side_calls += uo._num_external_side_calls;
  _num_interface_calls += uo._num_interface_calls;
}
