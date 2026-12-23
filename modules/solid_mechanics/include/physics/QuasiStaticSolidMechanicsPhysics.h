//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "QuasiStaticSolidMechanicsPhysicsBase.h"
#include "libmesh/point.h"

class QuasiStaticSolidMechanicsPhysics : public QuasiStaticSolidMechanicsPhysicsBase
{
public:
  static InputParameters validParams();

  QuasiStaticSolidMechanicsPhysics(const InputParameters & params);

  virtual void act();

  /// Eigenstrain names passed to the strain calculator, including those collected by
  /// automatic_eigenstrain_names once the materials have been added
  const std::vector<MaterialPropertyName> & eigenstrainNames() const { return _eigenstrain_names; }

protected:
  void actSubdomainChecks();
  void actOutputGeneration();
  void actEigenstrainNames();
  void actOutputMatProp();
  void actGatherActionParameters();
  void verifyOrderAndFamilyOutputs();
  void actLagrangianKernelStrain();
  void actStressDivergenceTensorsStrain();

  virtual std::string getKernelType();
  virtual InputParameters getKernelParameters(std::string type);

  /// Variables of the displacement system, other than the displacements and the temperature, with
  /// respect to which the eigenstrain derivatives are declared on all subdomains of this physics
  std::vector<VariableName> eigenstrainDerivativeVariables() const;

  /// Apply `compatibility_mode` remapping to a property name pulled from the `_rank_two_*`
  /// output tables: in compat mode the NEW pipeline writes Cauchy stress + rotated mechanical
  /// strain under different names than the OLD pipeline. Outside compat mode this is the identity.
  std::string remapCompatOutputProp(const std::string & prop_name) const;

  /**
   * Helper function to decode `generate_outputs` options using a "table" of
   * scalar output quantities and a "setup" lambda that performs the input parameter
   * setup for the output material object.
   */
  template <typename T, typename T2>
  bool setupOutput(std::string out, T table, T2 setup);

  ///@{ displacement variables
  std::vector<VariableName> _displacements;

  /// Number of displacement variables
  unsigned int _ndisp;

  /// Coupled displacement variables
  std::vector<VariableName> _coupled_displacements;
  ///@}

  ///@{ residual debugging
  std::vector<AuxVariableName> _save_in;
  std::vector<AuxVariableName> _diag_save_in;
  ///@}

  Moose::CoordinateSystemType _coord_system;

  /// if this vector is not empty the variables, kernels and materials are restricted to these subdomains
  std::vector<SubdomainName> _subdomain_names;

  /// set generated from the passed in vector of subdomain names
  std::set<SubdomainID> _subdomain_ids;

  /// set generated from the combined block restrictions of all SolidMechanics/Master action blocks
  std::set<SubdomainID> _subdomain_id_union;

  /// strain formulation
  enum class Strain
  {
    Small,
    Finite
  } _strain;

  /// strain formulation
  enum class StrainAndIncrement
  {
    SmallTotal,
    FiniteTotal,
    SmallIncremental,
    FiniteIncremental
  } _strain_and_increment;

  /// use an out of plane stress/strain formulation
  enum class PlanarFormulation
  {
    None,
    WeakPlaneStress,
    PlaneStrain,
    GeneralizedPlaneStrain,
  } _planar_formulation;

  enum class OutOfPlaneDirection
  {
    x,
    y,
    z
  };

  const OutOfPlaneDirection _out_of_plane_direction;

  /// base name for the current master action block
  const std::string _base_name;

  /// use displaced mesh (true unless _strain is SMALL)
  bool _use_displaced_mesh;

  /// output materials to generate scalar stress/strain tensor quantities
  std::vector<std::string> _generate_output;
  MultiMooseEnum _material_output_order;
  MultiMooseEnum _material_output_family;

  /// booleans used to determine if cylindrical axis points are passed
  bool _cylindrical_axis_point1_valid;
  bool _cylindrical_axis_point2_valid;
  bool _direction_valid;
  bool _verbose;

  /// points used to determine axis of rotation for cylindrical stress/strain quantities
  Point _cylindrical_axis_point1;
  Point _cylindrical_axis_point2;
  Point _direction;

  /// booleans used to determine if spherical center point is passed
  bool _spherical_center_point_valid;

  /// center point for spherical stress/strain quantities
  Point _spherical_center_point;

  /// automatically gather names of eigenstrain tensors provided by simulation objects
  const bool _auto_eigenstrain;

  std::vector<MaterialPropertyName> _eigenstrain_names;

  /// OLD-compat shim: auto-configures the Lagrangian kernel system to reproduce
  /// `StressDivergenceTensors + ComputeFiniteStrain + ComputeStressBase` bit-for-bit when set.
  const bool _compatibility_mode;

  /// New or old kernel system. True if `new_system = true` OR `compatibility_mode = true`.
  const bool _lagrangian_kernels;

  /// Simplified flag for small/large deformations, Lagrangian kernel system
  const bool _lk_large_kinematics;

  /// New kernel system kinematics types
  enum class LKFormulation
  {
    Total,
    Updated
  };
  const LKFormulation _lk_formulation;

  /// Simplified volumetric locking correction flag for new kernels
  const bool _lk_locking;

  /// Flag indicating if the homogenization system is present for new kernels
  bool _lk_homogenization;

  // Helper to translate into MOOSE talk
  static const std::map<unsigned int, std::string> _order_mapper;
  // Name of the homogenization scalar variable
  const std::string _hname = "hvar";
  // Name of the integrator
  const std::string _integrator_name = "integrator";
  // Name of the homogenization strain
  const std::string _homogenization_strain_name = "homogenization_gradient";
  // Other homogenization info
  MultiMooseEnum _constraint_types;
  std::vector<FunctionName> _targets;
  /// Whether to use the off diagonal scalar jacobian for the homogenization system
  const bool _lk_h_off_jac;
};

template <typename T, typename T2>
bool
QuasiStaticSolidMechanicsPhysics::setupOutput(std::string out, T table, T2 setup)
{
  for (const auto & t1 : table)
  {
    // find the officially supported properties
    for (const auto & t2 : t1.second.second)
      if (t1.first + '_' + t2 == out)
      {
        const auto it = _rank_two_cartesian_component_table.find(t2);
        if (it != _rank_two_cartesian_component_table.end())
        {
          setup(it->second, t1.second.first);
          return true;
        }
        else
          mooseError("Internal error. The permitted tensor shortcuts must be keys in the "
                     "'_rank_two_cartesian_component_table'.");
      }

    // check for custom properties
    auto prefix = t1.first + '_';
    if (out.substr(0, prefix.length()) == prefix)
    {
      setup(out.substr(prefix.length()), t1.second.first);
      return true;
    }
  }

  return false;
}
