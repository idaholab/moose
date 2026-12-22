//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MooseApp.h"
#include "CSGOnlyAction.h"
#include "CSGAction.h"
#include "CSGBase.h"
#include "MeshGenerator.h"

registerMooseAction("MooseApp", CSGOnlyAction, "csg_only");
registerMooseAction("MooseApp", CSGOnlyAction, "setup_mesh");
registerMooseAction("MooseApp", CSGOnlyAction, "execute_csg_generators");

InputParameters
CSGOnlyAction::validParams()
{
  return Action::validParams();
}

CSGOnlyAction::CSGOnlyAction(const InputParameters & params) : Action(params) {}

void
CSGOnlyAction::act()
{
  if (_current_task == "setup_mesh")
  {
    if (!_mesh)
      mooseError("Cannot generate CSG object without a [Mesh] block in the input file");
    _app.getMeshGeneratorSystem().setCSGOnly();
  }
  else if (_current_task == "execute_csg_generators")
  {
    const auto final_mg_name = _app.getMeshGeneratorSystem().getFinalMeshGeneratorName();
    const auto ordered_mg = _app.getMeshGeneratorSystem().getOrderedMeshGenerators();

    for (const auto & generator_set : ordered_mg)
      for (const auto & generator : generator_set)
      {
        auto csg_obj = generator->generateInternalCSG();
        const auto & name = generator->name();
        // If we are running generateCSG for final generator, store CSG object for use in csg_only
        // task
        if (name == final_mg_name)
        {
          _csg_obj = std::move(csg_obj);
          return;
        }
        else
        {
          // Store CSG object created by mesh generator for use by downstream MG's
          _app.getMeshGeneratorSystem().saveOutputCSGBase(name, csg_obj);
        }
      }
  }
  else if (_current_task == "csg_only")
  {
    const auto final_mg_name = _app.getMeshGeneratorSystem().getFinalMeshGeneratorName();
    if (!_csg_obj)
      mooseError("Expecting final generator with name " + final_mg_name +
                 " but not found in mesh generator tree");

    // Optional [ConstructiveSolidGeometry] block with output options
    const auto csg_actions = _awh.getActions<CSGAction>();
    const CSGAction * const csg_block = csg_actions.empty() ? nullptr : *csg_actions.begin();

    // Assign names to ID-based CSG materials from [ConstructiveSolidGeometry]/material_ids and
    // material_names. This is done before engineering units are expanded so that the objects
    // created by the expansion inherit the names.
    if (csg_block && !csg_block->getMaterialNames().empty())
    {
      const auto [unused_ids, unmapped_ids, replaced_names] =
          _csg_obj->applyMaterialNames(csg_block->getMaterialNames());
      // Written to Moose::out because CSG-only mode exits before the console output is set up
      if (csg_block->getParam<bool>("verbose"))
      {
        Moose::out << "CSG material names:\n";
        std::map<std::string, std::vector<unsigned int>> ids_by_name;
        for (const auto & [id, name] : csg_block->getMaterialNames())
        {
          Moose::out << "  ID " << id << " -> " << name;
          if (unused_ids.count(id))
            Moose::out << " (unused in this geometry)";
          if (const auto it = replaced_names.find(id); it != replaced_names.end())
            Moose::out << " (replaces existing name(s) " << Moose::stringify(it->second) << ")";
          Moose::out << "\n";
          ids_by_name[name].push_back(id);
        }
        // Several IDs may intentionally share a material, so this is noted rather than warned about
        for (const auto & [name, ids] : ids_by_name)
          if (ids.size() > 1)
            Moose::out << "Material name '" << name
                       << "' is assigned to multiple material IDs: " << Moose::stringify(ids)
                       << "\n";
      }
      if (!unmapped_ids.empty())
        csg_block->paramWarning("material_ids",
                                "CSG material ID(s) ",
                                Moose::stringify(unmapped_ids),
                                " have no entry in material_ids and are output with an ID only.");
    }

    // A downstream code needs a single name for each material ID, so warn when mesh generators
    // gave one ID different names that material_ids and material_names did not override
    if (const auto conflicts = _csg_obj->getConflictingMaterialNames(); !conflicts.empty())
    {
      std::string conflict_list;
      for (const auto & [id, names] : conflicts)
        conflict_list += "\n  ID " + std::to_string(id) + ": " + Moose::stringify(names);
      mooseWarning("CSG material IDs with more than one material name:",
                   conflict_list,
                   "\nAssign a single name to each of these IDs with the material_ids and "
                   "material_names parameters of [ConstructiveSolidGeometry].");
    }

    // Engineering units are expanded unless [ConstructiveSolidGeometry]/expand_units = false
    if (!csg_block || csg_block->getParam<bool>("expand_units"))
      _csg_obj->expandAllEngUnits();

    Moose::out << "Outputting CSGBase object for " + final_mg_name + "\n";

    auto csg_json = _csg_obj->generateOutput();

    // write generated json to file. Filename will be based on optional argument to
    // --csg-only, then on [ConstructiveSolidGeometry]/output_file. If neither is provided, the
    // output name will be based on the filename
    std::string json_out = _app.parameters().get<std::string>("csg_only");
    if (json_out.empty() && csg_block && csg_block->isParamValid("output_file"))
      json_out = csg_block->getParam<std::string>("output_file");
    if (json_out.empty())
      json_out = _app.getOutputFileBase() + "_csg.json";

    std::ofstream csg_file;
    csg_file.open(json_out);
    csg_file << csg_json.dump(/*indent=*/2);
    csg_file.close();
  }
}
