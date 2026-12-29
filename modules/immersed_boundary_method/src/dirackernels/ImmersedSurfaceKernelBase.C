//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "ImmersedSurfaceKernelBase.h"
#include "DiracKernelInfo.h"
#include "FEProblemBase.h"
#include "ImmersedIGA.h"
#include "PointInSurfaceCheckInterface.h"

#include "libmesh/elem.h"

#include <algorithm>
#include <iterator>

InputParameters
ImmersedSurfaceKernelBase::validParams()
{
  InputParameters params = ADDiracKernel::validParams();
  params.addRequiredParam<UserObjectName>(
      "surface_quadrature", "ImmersedSurfaceQuadrature providing points on the immersed surface.");
  // Apply weights in the surface residuals, including all facets at a merged point.
  params.set<bool>("drop_duplicate_points") = true;
  params.suppressParameter<bool>("drop_duplicate_points");
  return params;
}

ImmersedSurfaceKernelBase::ImmersedSurfaceKernelBase(const InputParameters & parameters)
  : ADDiracKernel(parameters),
    _surface(getUserObject<ImmersedSurfaceQuadrature>("surface_quadrature"))
{
}

Real
ImmersedSurfaceKernelBase::interfaceContrast() const
{
  const auto * mask = dynamic_cast<const ImmersedIGA *>(_fe_problem.getXFEM().get());
  const bool supplied = isParamValid("outside_factor");
  if (!mask)
    return supplied ? 1 - getParam<Real>("outside_factor") : 1;

  const auto & classifier =
      _fe_problem.getUserObjectBase(_surface.getParam<UserObjectName>("in_out_test"));
  const Real epsilon =
      mask->outsideFactor(dynamic_cast<const PointInSurfaceCheckInterface *>(&classifier),
                          _surface.getParam<MooseEnum>("physical_domain") == "inside");
  if (supplied && getParam<Real>("outside_factor") != epsilon)
    paramError("outside_factor", "The wall weight must match ImmersedIGA/outside_factor.");
  return 1 - epsilon;
}

void
ImmersedSurfaceKernelBase::addPoints()
{
  _rules.clear();
  for (const auto & [elem, points] : _surface.pointsByElement())
  {
    if (elem->processor_id() != processor_id() || !hasBlocks(elem->subdomain_id()))
      continue;

    // The framework assembles the union of points from every Dirac kernel in this element.
    // Other kernels can precede us, and addPoint merges locations within libMesh::TOLERANCE.
    auto & shared = _dirac_kernel_info.getPoints()[elem].first;
    auto & rules = _rules[elem];
    for (const auto i : index_range(points))
    {
      const auto & sp = points[i];
      const auto old_size = shared.size();
      _dirac_kernel_info.addPoint(elem, sp.point);
      rules.resize(shared.size());
      std::size_t qp = old_size;
      if (qp == shared.size())
      {
        if (i < shared.size() && shared[i] == sp.point)
          qp = i;
        else
        {
          const auto match = std::find_if(
              shared.begin(),
              shared.end(),
              [&](const Point & p)
              { return (p - sp.point).norm_sq() < libMesh::TOLERANCE * libMesh::TOLERANCE; });
          if (match == shared.end())
            mooseError("Cannot find the registered immersed quadrature point ", sp.point, ".");
          qp = std::distance(shared.begin(), match);
        }
      }
      // The framework tests activation against our local list at the shared representative.
      // Register that representative: two independent fuzzy merges of the raw points can
      // retain different locations and discard a whole facet's load.
      _local_dirac_kernel_info.addPoint(elem, shared[qp]);
      auto & rule = rules[qp];
      rule.weight += sp.weight;
      rule.weighted_normal.add_scaled(sp.normal, sp.weight);
      rule.samples.push_back(&sp);
    }
  }
}

const ImmersedSurfaceKernelBase::SurfaceRule &
ImmersedSurfaceKernelBase::surfaceRule() const
{
  const auto & rules = libmesh_map_find(_rules, _current_elem);
  // A later kernel can append a distinct point close enough to activate the local Dirac test.
  // All our facet contributions have already been assigned to their first shared representative.
  static const SurfaceRule empty;
  return _qp < rules.size() ? rules[_qp] : empty;
}
