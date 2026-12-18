//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include <numeric>

#include "ActionComponent.h"
#include "ComponentMeshTransformHelper.h"
#include "ActionComponentConvergenceInterface.h"
#include "NamingInterface.h"
#include "HeatStructureInterfaceAC.h"

/**
 * Base class for 2D heat-conducting solid ActionComponents (see HeatStructureCylindricalAC/
 * HeatStructurePlateAC).
 *
 * The mesh is divided along the transverse direction into named regions (materials), each
 * built as its own GeneratedMeshGenerator, then combined with StackGenerator (which stitches
 * consecutive regions' shared top/bottom boundaries). Boundaries are named to match classic THM's
 * convention: '<name>:inner'/'<name>:outer' (aggregate transverse faces), '<name>:start'/
 * '<name>:end' (aggregate axial faces), '<name>:<region>:start'/'<name>:<region>:end' (per-region
 * axial faces), and '<name>:<region_i>:<region_j>' (interior region interfaces). Unlike classic
 * Component2D, each region is made of one or more axial sections ('length'/'n_elems' list one entry
 * per section). If there is more than one section, the sections are named by 'axial_region_names'
 * and additional boundaries are created, as in classic THM: '<name>:<axial_region>:inner'/
 * '<name>:<axial_region>:outer' and '<name>:<region>:<axial_region_i>:<axial_region_j>' (the
 * interior axial interfaces of each radial region).
 *
 * The heat conduction physics is created by HeatStructureInterfaceAC.
 */
class HeatStructure2DAC : public virtual ActionComponent,
                          public HeatStructureInterfaceAC,
                          public ComponentMeshTransformHelper,
                          public NamingInterface,
                          public ActionComponentConvergenceInterface
{
public:
  static InputParameters validParams();
  HeatStructure2DAC(const InputParameters & params);

  /// Type of an exterior boundary, mirroring classic THM's Component2D::ExternalBoundaryType
  enum class ExteriorBoundaryType
  {
    INNER,
    OUTER,
    START,
    END
  };

  /// Number of units represented by this heat structure
  virtual Real numberOfUnits() const override { return _n_units; }
  /// Total length of the heat structure (summed over its axial sections)
  virtual Real length() const override { return _length; }
  virtual const std::vector<BoundaryName> & outerSurfaceBoundaries() const override
  {
    return _exterior_boundaries;
  }
  /// Type of the exterior boundary \p boundary; errors if it is not an exterior boundary
  ExteriorBoundaryType getExteriorBoundaryType(const BoundaryName & boundary) const;
  /// Whether \p boundary is a boundary of this heat structure, external or interior
  bool hasBoundary(const BoundaryName & boundary) const;
  /// Area of the boundary \p boundary of one unit of the heat structure, mirroring classic THM's
  /// Component2D::getBoundaryArea()
  Real getBoundaryArea(const BoundaryName & boundary) const;
  /// Total width of the heat structure
  Real totalWidth() const { return std::accumulate(_widths.begin(), _widths.end(), 0.0); }

  /// Perimeter of one unit of the heat structure on the given side (NaN for the start/end sides,
  /// which have no well-defined perimeter), mirroring HeatStructureBase::getUnitPerimeter()
  virtual Real getUnitPerimeter(ExteriorBoundaryType side) const = 0;
  /// Area of a boundary of the given \p length and at the distance \p y from the inner side of the
  /// heat structure, whose normal is in the transverse direction
  virtual Real computeRadialBoundaryArea(Real length, Real y) const = 0;
  /// Area of a boundary between the distances \p y_min and \p y_max from the inner side of the heat
  /// structure, whose normal is in the axial direction
  virtual Real computeAxialBoundaryArea(Real y_min, Real y_max) const = 0;

  /// Name of the nonlinear convergence of the heat structure, which is only available if the
  /// 'solid_properties' are provided
  virtual std::optional<ConvergenceName> nonlinearConvergenceName() const override;

protected:
  virtual void addMeshGenerators() override;
  virtual void addMaterials() override;
  virtual void checkIntegrity() override;
  virtual void actOnAdditionalTasks() override;

  /// Adds the objects that ComponentsConvergence uses: the temperature step and residual of each
  /// region, and their combination into one Convergence object
  void addConvergence();

  /// Returns the transverse offset of the innermost region's inner face from the component's
  /// own axis - the inner radius for a cylindrical heat structure, or 0 for a plate
  virtual Real transverseOffset() const = 0;

  /// Returns the names of all exterior boundaries
  std::vector<BoundaryName> buildExteriorBoundaries() const;

  /// Adds a single region's material properties from the 'solid_properties'/'solid_properties_T_ref'
  /// convenience parameters
  void addConstantDensitySolidPropertiesMaterial(const UserObjectName & sp_name,
                                                 Real T_ref,
                                                 const SubdomainName & block);

  /// Width of each transverse region
  std::vector<Real> _widths;
  /// Number of elements of each transverse region
  std::vector<unsigned int> _n_part_elems;

  /// Number of units represented by this heat structure
  const Real _n_units;

  /// Length of each axial section
  const std::vector<Real> _lengths;
  /// Number of axial elements of each axial section
  const std::vector<unsigned int> _n_elems;
  /// Names of the axial sections (empty if there is a single, unnamed section)
  const std::vector<std::string> _axial_region_names;
  /// Total length of the heat structure
  const Real _length;
  /// Whether 2nd order elements are used
  const bool _second_order;
  /// Whether the axial sections are named, so that per-section boundaries exist
  const bool _has_axial_regions;
  /// All exterior boundaries, including those that overlap
  std::vector<BoundaryName> _exterior_boundaries;
};
