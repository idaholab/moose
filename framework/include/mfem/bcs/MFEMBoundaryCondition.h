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

#include "MFEMObject.h"
#include "MFEMBoundaryRestrictable.h"
#include "MFEMContainers.h"
#include "Function.h"

class MFEMBoundaryCondition : public MFEMObject, public MFEMBoundaryRestrictable
{
public:
  static InputParameters validParams();

  MFEMBoundaryCondition(const InputParameters & parameters);
  virtual ~MFEMBoundaryCondition() = default;

  /// Get name of the test variable labelling the weak form this bc is added to
  const VariableName & getTestVariableName() const { return _test_var_name; }

protected:
  /// Construct a boundary condition whose boundary restriction refers to the mesh of
  /// @p mesh_var_name, for boundary conditions whose test variable may not be defined on a mesh.
  MFEMBoundaryCondition(const InputParameters & parameters, const VariableName & mesh_var_name);

  /// Name of (the test variable associated with) the weak form that the bc is applied to.
  const VariableName & _test_var_name;
};

#endif
