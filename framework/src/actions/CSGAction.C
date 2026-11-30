//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CSGAction.h"

registerMooseAction("MooseApp", CSGAction, "no_action");

InputParameters
CSGAction::validParams()
{
  InputParameters params = Action::validParams();
  params.addClassDescription("Controls the generation of the Constructive Solid Geometry (CSG) "
                             "representation of the mesh generators in the input file.");
  params.addParam<bool>(
      "generate_csg",
      true,
      "Whether to generate and output the CSG representation of the mesh generators instead of "
      "the finite element mesh, then exit. Ignored when --mesh-only, --split-mesh, or "
      "--parse-neml2-only is passed on the command line.");
  // A plain string rather than a FileName so that the path is relative to the working directory,
  // consistent with the --csg-only <path> command line argument
  params.addParam<std::string>("output_file",
                               "Name of the CSG JSON output file (Default: "
                               "\"<file_base>_csg.json\"). Overridden by --csg-only <path>.");
  params.addParam<bool>(
      "expand_units",
      true,
      "Whether to expand all engineering units into basic CSG components before output.");
  params.addParam<std::vector<unsigned int>>(
      "material_ids",
      "IDs of the CSG materials to name, each paired with the corresponding entry of "
      "material_names.");
  params.addParam<std::vector<std::string>>(
      "material_names",
      "Names of the CSG materials, as they appear in the material definitions of the downstream "
      "code, paired with material_ids. Each material keeps its ID and gains its name.");
  params.addParam<bool>("verbose",
                        false,
                        "Whether to print additional information about the CSG generation, "
                        "including the material name assigned to each material ID.");
  return params;
}

CSGAction::CSGAction(const InputParameters & params)
  : Action(params), InputParametersChecksUtils<CSGAction>(this)
{
  checkParamsBothSetOrNotSet("material_ids", "material_names");
  checkVectorParamsSameLength<unsigned int, std::string>("material_ids", "material_names");
  if (isParamValid("material_ids"))
  {
    const auto & ids = getParam<std::vector<unsigned int>>("material_ids");
    const auto & names = getParam<std::vector<std::string>>("material_names");
    for (const auto i : index_range(ids))
      if (!_material_names.emplace(ids[i], names[i]).second)
        paramError("material_ids", "Material ID ", ids[i], " is listed more than once.");
  }
}

void
CSGAction::act()
{
}
