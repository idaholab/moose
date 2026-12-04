//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "KokkosDirichletBCBase.h"

namespace Moose::Kokkos
{

template <bool is_ad>
InputParameters
DirichletBCBaseTempl<is_ad>::validParams()
{
  InputParameters params = Base::validParams();
  params.addParam<bool>(
      "preset", true, "Whether or not to preset the BC (apply the value before the solve begins).");
  return params;
}

template <bool is_ad>
DirichletBCBaseTempl<is_ad>::DirichletBCBaseTempl(const InputParameters & parameters)
  : Base(parameters),
    _preset(this->template getParam<bool>("preset")),
    _nodal_value(makeNodalValue())
{
}

template <bool is_ad>
void
DirichletBCBaseTempl<is_ad>::presetSolution(TagID tag)
{
  _thread.resize(_vars.size(), numKokkosBoundaryNodes());

  _solution_tag = tag;

  Policy policy(0, _thread.size());

  auto dispatcher = this->template buildDeformationDispatcher<PresetLoop>(this);

  dispatcher->parallelFor(policy);
}

template class DirichletBCBaseTempl<false>;
template class DirichletBCBaseTempl<true>;

} // namespace Moose::Kokkos
