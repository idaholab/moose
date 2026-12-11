//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMAssemblyInterface.h"
#include "FEProblemBase.h"
#include "MooseObject.h"
#include "SCM.h"
#include "SubChannelMesh.h"

InputParameters
SCMAssemblyInterface::validParams()
{
  InputParameters params = emptyInputParameters();
  params.addParam<unsigned int>(
      "assembly",
      0,
      "The assembly of an SCM core to act on, in the numbering of the core mesh generator. A "
      "single assembly is assembly 0.");
  return params;
}

SCMAssemblyInterface::SCMAssemblyInterface(const MooseObject * moose_object)
  : _scm_assembly(moose_object->getParam<unsigned int>("assembly")),
    _scm_assembly_mesh(SCM::getConstMesh<SubChannelMesh>(
        moose_object->getCheckedPointerParam<FEProblemBase *>("_fe_problem_base")->mesh()))
{
  const auto & mesh = _scm_assembly_mesh;
  if (_scm_assembly >= mesh.getNumAssemblies())
    moose_object->paramError("assembly",
                             "The mesh has ",
                             mesh.getNumAssemblies(),
                             " assemblies, so 'assembly' must be smaller than that.");
}

bool
SCMAssemblyInterface::ownsSCMAssembly() const
{
  return _scm_assembly_mesh.ownsAssembly(_scm_assembly);
}

processor_id_type
SCMAssemblyInterface::scmAssemblyProcessorId() const
{
  return _scm_assembly_mesh.assemblyProcessorId(_scm_assembly);
}
