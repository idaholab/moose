//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "NEML2Action.h"
#include "NEML2ActionCommon.h"
#include "FEProblem.h"
#include "Factory.h"
#include "NEML2Utils.h"
#include "InputParameterWarehouse.h"
#include "MooseMesh.h"
#include "MooseMeshUtils.h"
#include "MooseUtils.h"

#include "libmesh/boundary_info.h"
#include "libmesh/elem.h"

#ifdef NEML2_ENABLED
#include <algorithm>

// parseLag / lagName / contains are shared with NEML2ModelExecutor and live in NEML2Utils so the
// NEML2 unity build does not see duplicate definitions.
using NEML2Utils::contains;
using NEML2Utils::lagName;
using NEML2Utils::parseLag;

namespace
{
// Map a NEML2 variable base shape to the corresponding MOOSE C++ tensor type string. Returns an
// empty string if the shape is not (yet) supported. A derivative block's type is obtained by
// passing the concatenation of the output and input base shapes.
std::string
shapeToMooseType(const std::vector<int64_t> & s)
{
  if (s.empty())
    return "Real";
  if (s == std::vector<int64_t>{3})
    return "RealVectorValue";
  if (s == std::vector<int64_t>{6})
    return "SymmetricRankTwoTensor";
  if (s == std::vector<int64_t>{3, 3})
    return "RankTwoTensor";
  if (s == std::vector<int64_t>{6, 6})
    return "SymmetricRankFourTensor";
  if (s == std::vector<int64_t>{3, 3, 3, 3})
    return "RankFourTensor";
  return "";
}

// Build a name -> base-shape lookup for the model's inputs / outputs.
std::map<std::string, std::vector<int64_t>>
shapeMap(const std::vector<std::string> & names, const std::vector<std::vector<int64_t>> & shapes)
{
  std::map<std::string, std::vector<int64_t>> m;
  for (std::size_t i = 0; i < names.size(); ++i)
    m[names[i]] = shapes[i];
  return m;
}
}
#endif

registerMooseAction("MooseApp", NEML2Action, "parse_neml2");
registerMooseAction("MooseApp", NEML2Action, "add_material");
registerMooseAction("MooseApp", NEML2Action, "add_user_object");

InputParameters
NEML2Action::validParams()
{
  InputParameters params = NEML2ActionCommon::commonParams();
  params.addClassDescription("Set up the NEML2 material model");
  params.addParam<std::string>("executor_name",
                               "Name of the NEML2ModelExecutor user object. The default name is "
                               "'neml2_<model-name>_<block-name>' where <model-name> is the NEML2 "
                               "model's name, and <block-name> is this action sub-block's name.");
  params.addParam<std::string>(
      "batch_index_generator_name",
      "Name of the NEML2BatchIndexGenerator user object. The default name is "
      "'neml2_index_<model-name>_<block-name>' where <model-name> is the NEML2 model's name, and "
      "<block-name> is this action sub-block's name.");
  params.addParam<std::vector<SubdomainName>>(
      "block", {}, "List of blocks (subdomains) where the material model is defined");
  params.addParam<bool>(
      "volume",
      true,
      "Whether to evaluate the material model at element-interior quadrature points");
  params.addParam<std::vector<BoundaryName>>(
      "boundary",
      {},
      "Sidesets where the material model is evaluated on the element that owns each side, which "
      "must be in the NEML2 domain ('block', or all blocks when empty). Pass "
      "'ANY_DOMAIN_BOUNDARY_ID' to select every sideset on the boundary of the NEML2 domain, i.e. "
      "whose sides have no other element or one outside the domain.");
  params.addParam<std::vector<BoundaryName>>(
      "interface",
      {},
      "Internal interfaces where the material model is evaluated on both sides: the elements on "
      "both sides of each selected side must lie in the NEML2 domain ('block', or all blocks when "
      "empty). Pass 'ANY_DOMAIN_INTERNAL_BOUNDARY_ID' to select every such sideset.");
  // Block materials need no hint: the same material is reinit'd as BLOCK/FACE/NEIGHBOR data and the
  // gatherer reads the store for where it is. A true InterfaceMaterial instead lives in the
  // separate INTERFACE_MATERIAL_DATA store, which the native block/face/neighbor selection never
  // picks. Since this action builds its gatherers on add_user_object -- before materials exist --
  // it cannot query the warehouse to tell the two apart from a property name alone, so the
  // interface-material inputs are named here. Per-input so one action can mix both (e.g. 'jump'
  // from an InterfaceMaterial and 'stiffness' from a block material).
  params.addParam<std::vector<MaterialPropertyName>>(
      "interface_material_inputs",
      {},
      "MATERIAL inputs supplied by a true InterfaceMaterial (read from interface material data "
      "instead of the volume/side material data). Ignored for non-MATERIAL inputs.");
  return params;
}

NEML2Action::NEML2Action(const InputParameters & params)
  : Action(params),
    _executor_name(isParamValid("executor_name")
                       ? getParam<std::string>("executor_name")
                       : "neml2_" + getParam<std::string>("model") + "_" + name()),
    _idx_generator_name(isParamValid("batch_index_generator_name")
                            ? getParam<std::string>("batch_index_generator_name")
                            : "neml2_index_" + getParam<std::string>("model") + "_" + name()),
    _block(getParam<std::vector<SubdomainName>>("block")),
    _volume(getParam<bool>("volume")),
    _boundary(getParam<std::vector<BoundaryName>>("boundary")),
    _interface(getParam<std::vector<BoundaryName>>("interface")),
    _interface_material_inputs(
        getParam<std::vector<MaterialPropertyName>>("interface_material_inputs")),
    _skip_input_variables(getParam<std::vector<std::string>>("skip_input_variables"))
{
  NEML2Utils::assertNEML2Enabled();

  // Apply parameters under the common area, i.e., under [NEML2]
  const auto & all_params = _app.getInputParameterWarehouse().getInputParameters();
  auto & sub_block_params = *(all_params.find(uniqueActionName())->second.get());
  const auto & common_action = getCommonAction();
  sub_block_params.applyParameters(common_action.parameters());

  // Set up optional output variable initialization
  auto init_vars = getParam<std::vector<MaterialPropertyName>>("initialize_outputs");
  auto init_vals = getParam<std::vector<MaterialPropertyName>>("initialize_output_values");
  if (init_vars.size() != init_vals.size())
    paramError("initialize_outputs",
               "initialize_outputs should have the same length as initialize_output_values");
  for (auto i : index_range(init_vars))
    _initialize_output_values[init_vars[i]] = init_vals[i];

  // Set up additional outputs for each requested material property
  auto outputs = getParam<std::vector<MaterialPropertyName>>("export_outputs");
  auto output_targets = getParam<std::vector<std::vector<OutputName>>>("export_output_targets");
  if (outputs.size() != output_targets.size())
    paramError("export_outputs",
               "export_outputs should have the same length as export_output_targets");
  for (auto i : index_range(outputs))
    _export_output_targets[outputs[i]] = output_targets[i];

#ifdef NEML2_ENABLED
  // Route NEML2's log output to MOOSE's console before any model is built/introspected.
  NEML2Utils::redirectLogsToConsole(_console);

  _cli_args = getParam<std::vector<std::string>>("cli_args");

  // Build a model handle for setup-time introspection only (reading I/O names + base shapes to
  // wire the MOOSE<->NEML2 transfers). cpp-eager reads the source 'input' (importing any 'load'
  // Python extensions); cpp-aoti reads the compiled-artifact folder 'input'. 'cli_args' is
  // currently not forwarded (NEML2 v3's load takes no extra parse arguments).
  const bool eager = getParam<bool>("eager");
  const auto load_files = getParam<std::vector<DataFileName>>("load");

  if (!isParamValid("input"))
    paramError(
        "input",
        "'input' (the NEML2 source '.i' for cpp-eager, or the neml2-compile artifact folder for "
        "cpp-aoti) is required.");
  if (!eager && !load_files.empty())
    paramError("load",
               "The 'load' parameter is only valid with the cpp-eager runtime (eager=true).");

  // Device list (default app device) + per-device chunk sizes; mirrors NEML2ModelInterface so the
  // introspection handle and the runtime executor resolve devices identically.
  auto devices = getParam<std::vector<std::string>>("device");
  if (devices.empty())
    devices = {at::Device(_app.getLibtorchDevice()).str()};
  auto db = getParam<std::vector<unsigned int>>("device_batch");
  if (db.empty())
    db = {0};
  if (db.size() != 1 && db.size() != devices.size())
    paramError("device_batch", "'device_batch' must have length 1 or the same length as 'device'.");
  const std::vector<std::size_t> batch_sizes(db.begin(), db.end());

  // Host MPI communicator for the cpp-aoti CUDA scheduler (read at construction only).
  const auto mpi_comm = comm().get();

  _fname = getParam<DataFileName>("input");
  const NEML2Utils::ScopedDefaultDtype scoped_dtype;
  _model = makeNEML2ModelHandle(eager,
                                std::string(_fname),
                                getParam<std::string>("model"),
                                devices,
                                batch_sizes,
                                &mpi_comm,
                                std::vector<std::string>(load_files.begin(), load_files.end()));
#endif
}

const NEML2ActionCommon &
NEML2Action::getCommonAction() const
{
  auto common_block = _awh.getActions<NEML2ActionCommon>();
  mooseAssert(common_block.size() == 1, "There must exist one and only one common NEML2 action.");
  return *common_block[0];
}

void
NEML2Action::addRelationshipManagers(Moose::RelationshipManagerType input_rm_type)
{
  // The NEML2 gatherers and batch index generator are DomainUserObjects, which require one layer of
  // neighbor ghosting (declared in DomainUserObject::validParams) so that neighbor data can be
  // reinitialized on internal sides in parallel. These user objects are created during the
  // add_user_object task, which is too late for their relationship managers to attach, so declare
  // the ghosting here on the action's behalf.
  auto params = _factory.getValidParams("NEML2BatchIndexGenerator");
  Action::addRelationshipManagers(input_rm_type, params);
}

#ifndef NEML2_ENABLED

void
NEML2Action::act()
{
}

bool
NEML2Action::producesProperty(const MaterialPropertyName &) const
{
  return false;
}

#else

static std::string
obscureObjectName(const std::string & name,
                  const std::string & prefix,
                  const std::string & suffix,
                  const std::string & block)
{
  return "__" + prefix + "_" + name + "_" + suffix + "_" + block + "__";
}

void
NEML2Action::act()
{
  if (_current_task == "parse_neml2")
  {
    if (_app.parameters().have_parameter<bool>("parse_neml2_only"))
      if (!_app.parameters().get<bool>("parse_neml2_only"))
        return;
    printSummary();
    return;
  }

  if (_current_task == "add_user_object")
  {
    resolveAndValidateEvaluationDomains();

    const bool is_blk = !_block.empty();
    const bool is_boundary = !_boundary.empty();
    const bool is_interface = !_interface.empty();

    if (!_volume && !is_boundary && !is_interface)
      paramError("volume",
                 "At least one NEML2 evaluation domain must be enabled with 'volume = true', a "
                 "nonempty 'boundary', or a nonempty 'interface'.");

    setupInputMappings(*_model);
    setupOutputMappings(*_model);
    setupDerivativeMappings(*_model);
    setupParameterMappings(*_model);
    setupParameterDerivativeMappings(*_model);

    checkStatefulConsistency(*_model);

    // Interface material data exists only in the internal-interface callback and therefore cannot
    // populate volume or external-boundary entries in the shared batch.
    if (!_interface_material_inputs.empty() && (_volume || is_boundary))
      paramError("interface_material_inputs",
                 "Interface material inputs require an interface-only evaluation domain. Disable "
                 "'volume' and leave 'boundary' empty, or use block/face material inputs that are "
                 "available in every selected domain.");
    if (!_interface_material_inputs.empty() && !is_interface)
      paramError("interface_material_inputs",
                 "Interface material inputs require at least one internal sideset in 'interface'.");

    // Every interface_material_inputs entry must be a real MATERIAL input. Otherwise a typo or a
    // non-MATERIAL name would be silently dropped in addGatherer and revert to the default
    // volume/side routing, producing wrong results with no error.
    for (const auto & name : _interface_material_inputs)
    {
      const auto it = std::find_if(
          _inputs.begin(), _inputs.end(), [&](const auto & in) { return in.name == name; });
      if (it == _inputs.end())
        paramError("interface_material_inputs", "'", name, "' is not a NEML2 input of this model.");
      if (it->moose_type != NEML2Utils::MOOSEIOType::MATERIAL)
        paramError(
            "interface_material_inputs",
            "'",
            name,
            "' is mapped as ",
            NEML2Utils::stringify(it->moose_type),
            ", not MATERIAL; only MATERIAL inputs can be routed to interface material data.");
    }

    printSummary();

    // Create and register a MOOSEToNEML2 gatherer user object, returning its name
    auto addGatherer = [&](const std::string & moose_name,
                           const std::string & neml2_name,
                           NEML2Utils::MOOSEIOType moose_type,
                           const std::string & moose_tensor_type,
                           const std::string & suffix,
                           const std::string & type_prefix = "")
    {
      auto obj_name = obscureObjectName(moose_name, "moose_to_neml2", suffix, name());
      auto obj_type = "MOOSE" + type_prefix + moose_tensor_type + "ToNEML2";
      auto obj_params = _factory.getValidParams(obj_type);
      obj_params.set<std::string>("from_moose") = moose_name;
      obj_params.set<std::string>("to_neml2") = neml2_name;
      obj_params.set<MooseEnum>("quantity_type").assign(static_cast<int>(moose_type));
      if (is_blk)
        obj_params.set<std::vector<SubdomainName>>("block") = _block;
      obj_params.set<bool>("volume") = _volume;
      obj_params.set<std::vector<BoundaryName>>("boundaries") = _boundary;
      if (is_interface)
        obj_params.set<std::vector<BoundaryName>>("interface_boundaries") = _interface;
      // Only a MATERIAL input listed in 'interface_material_inputs' reads from interface material
      // data; every other input keeps the default volume/side (block/face-neighbor) source.
      if (moose_type == NEML2Utils::MOOSEIOType::MATERIAL &&
          std::find(_interface_material_inputs.begin(),
                    _interface_material_inputs.end(),
                    moose_name) != _interface_material_inputs.end())
        obj_params.set<bool>("from_interface_material") = true;
      _problem->addUserObject(obj_type, obj_name, obj_params);
      return obj_name;
    };

    // MOOSEToNEML2 input gatherers. The NEML2 target name carries the lag suffix (var~N); the
    // MOOSE source is the un-lagged base name, and old (lag 1) values are read with the "Old"
    // gatherer variant.
    std::vector<UserObjectName> gatherers;
    for (const auto & input : _inputs)
      gatherers.push_back(addGatherer(input.name,
                                      lagName(input.name, input.history_order),
                                      input.moose_type,
                                      input.moose_tensor_type,
                                      std::to_string(input.history_order),
                                      input.history_order == 1 ? "Old" : ""));

    // Additional NEML2Kernels that provide input data
    for (const auto & kernel_name : getParam<std::vector<std::string>>("input_kernels"))
    {
      if (!contains(_model->input_names(), kernel_name))
        paramError("input_kernels",
                   "The NEML2 kernel ",
                   kernel_name,
                   " name does not match any NEML2 input variable.");
      gatherers.push_back(kernel_name);
    }

    // MOOSEToNEML2 model-parameter gatherers (MOOSE data fed in as NEML2 model parameters). The
    // NEML2 target is the fully-qualified parameter name; the MOOSE source is the user-written
    // name.
    std::vector<UserObjectName> param_gatherers;
    for (const auto & param : _params)
      param_gatherers.push_back(addGatherer(
          param.moose_name, param.neml2_name, param.moose_type, param.moose_tensor_type, "param"));

    // The index generator UO
    {
      auto type = "NEML2BatchIndexGenerator";
      auto params = _factory.getValidParams(type);
      params.applyParameters(parameters());
      if (is_blk)
        params.set<std::vector<SubdomainName>>("block") = _block;
      params.set<bool>("volume") = _volume;
      params.set<std::vector<BoundaryName>>("boundaries") = _boundary;
      if (is_interface)
        params.set<std::vector<BoundaryName>>("interface_boundaries") = _interface;
      _problem->addUserObject(type, _idx_generator_name, params);
    }

    // The Executor UO
    {
      auto type = "NEML2ModelExecutor";
      auto params = _factory.getValidParams(type);
      params.applyParameters(parameters());
      params.set<std::unique_ptr<NEML2ModelHandle> *>("_neml2_model_handle") = &_model;
      params.set<UserObjectName>("batch_index_generator") = _idx_generator_name;
      params.set<std::vector<UserObjectName>>("gatherers") = gatherers;
      params.set<std::vector<UserObjectName>>("param_gatherers") = param_gatherers;
      _problem->addUserObject(type, _executor_name, params);
    }
  }

  if (_current_task == "add_material")
  {
    // Create and register NEML2ToMOOSE material property retrievers; `extra` lets each caller add
    // the bits that are unique to outputs vs. derivatives. Separate block and boundary materials
    // make MOOSE's material-property integrity checks enforce the selected evaluation domains.
    auto addRetriever = [&](const std::string & moose_name,
                            const std::string & neml2_var,
                            const std::string & moose_tensor_type,
                            auto && extra)
    {
      const auto obj_type = "NEML2ToMOOSE" + moose_tensor_type + "MaterialProperty";
      auto add = [&](const std::string & suffix, const auto & restrict_retriever)
      {
        auto obj_params = _factory.getValidParams(obj_type);
        obj_params.set<UserObjectName>("neml2_executor") = _executor_name;
        obj_params.set<MaterialPropertyName>("to_moose") = moose_name;
        obj_params.set<std::string>("from_neml2") = neml2_var;
        auto sides = _boundary;
        sides.insert(sides.end(), _interface.begin(), _interface.end());
        obj_params.set<std::vector<BoundaryName>>("evaluated_boundaries") = sides;
        restrict_retriever(obj_params);
        if (_export_output_targets.count(moose_name))
          obj_params.set<std::vector<OutputName>>("outputs") = _export_output_targets[moose_name];
        extra(obj_params);
        _problem->addMaterial(
            obj_type, obscureObjectName(moose_name, "neml2_to_moose", suffix, name()), obj_params);
      };

      if (_volume)
        add("volume",
            [&](InputParameters & p) { p.set<std::vector<SubdomainName>>("block") = _block; });

      auto sides = _boundary;
      sides.insert(sides.end(), _interface.begin(), _interface.end());
      if (!sides.empty())
      {
        std::sort(sides.begin(), sides.end());
        sides.erase(std::unique(sides.begin(), sides.end()), sides.end());
        add("side",
            [&](InputParameters & p) { p.set<std::vector<BoundaryName>>("boundary") = sides; });
      }
    };

    // NEML2ToMOOSE output retrievers
    for (const auto & output : _outputs)
    {
      if (output.moose_type != NEML2Utils::MOOSEIOType::MATERIAL)
        paramError("moose_output_types",
                   "Unsupported type corresponding to the moose output ",
                   output.name);
      addRetriever(output.name,
                   output.name,
                   output.moose_tensor_type,
                   [&](InputParameters & p)
                   {
                     if (_initialize_output_values.count(output.name))
                       p.set<MaterialPropertyName>("moose_material_property_init") =
                           _initialize_output_values[output.name];
                   });
    }

    // NEML2ToMOOSE derivative retrievers
    for (const auto & deriv : _derivs)
      addRetriever(deriv.name,
                   deriv.y,
                   deriv.moose_tensor_type,
                   [&](InputParameters & p)
                   { p.set<std::string>("neml2_input_derivative") = deriv.x; });

    // NEML2ToMOOSE parameter-derivative retrievers
    for (const auto & deriv : _param_derivs)
      addRetriever(deriv.name,
                   deriv.y,
                   deriv.moose_tensor_type,
                   [&](InputParameters & p)
                   { p.set<std::string>("neml2_parameter_derivative") = deriv.x; });
  }
}

NEML2Utils::MOOSEIOType
NEML2Action::inferMOOSEIOType(const std::string & name, bool is_scalar) const
{
  // only scalar-typed variables can come from a scalar variable, function, or field variable
  if (is_scalar)
  {
    bool is_time = _problem->isTransient() && (name == "t" || name == "time");
    bool has_scalar = _problem->hasScalarVariable(name);
    bool has_func = _problem->hasFunction(name);
    bool has_var = _problem->hasVariable(name);
    if (int(is_time) + int(has_scalar) + int(has_func) + int(has_var) > 1)
      mooseError("Trying to infer MOOSE data type for NEML2 variable ",
                 name,
                 ". The name matches multiple types (",
                 (is_time ? "time " : ""),
                 (has_scalar ? "scalar variable " : ""),
                 (has_func ? "function " : ""),
                 (has_var ? "variable " : ""),
                 "). To avoid ambiguity, please explicitly specify the type in the NEML2 action.");
    if (is_time)
      return NEML2Utils::MOOSEIOType::TIME;
    if (has_scalar)
      return NEML2Utils::MOOSEIOType::SCALAR;
    if (has_func)
      return NEML2Utils::MOOSEIOType::FUNCTION;
    if (has_var)
      return NEML2Utils::MOOSEIOType::VARIABLE;
    // if neither function nor variable exists, let's assume it's a material property
    // note that we can't explicitly check if a material property with the given name exists,
    // because materials are added _after_ user objects (see Moose.C)
  }

  // non-scalar can only come from material properties
  return NEML2Utils::MOOSEIOType::MATERIAL;
}

void
NEML2Action::setupInputMappings(const NEML2ModelHandle & model)
{
  const auto & kernels = getParam<std::vector<std::string>>("input_kernels");
  const auto & explicit_inputs = getParam<std::vector<std::string>>("inputs");
  const auto in_shapes = shapeMap(model.input_names(), model.input_base_shapes());

  // Default mapping
  for (const auto & vname : model.input_names())
  {
    const auto [base, order] = parseLag(vname);

    // user requested to skip (by base name)
    if (contains(_skip_input_variables, base))
      continue;

    // skip if the input is directly provided by a custom kernel (matched by full NEML2 name)
    if (contains(kernels, vname))
      continue;

    // skip stateful (old) inputs when managing state advance on the compute device
    if (getParam<bool>("manage_state_advance") && order > 0)
      continue;

    // An order-0 input that is ALSO a model output is an in-place-updated unknown (e.g. an
    // ImplicitUpdate initial guess that has no old counterpart). The default gatherer would read
    // its own stale output material -- the previous converged step's value -- as the "current"
    // initial guess, warm-starting a rate-like unknown from a value that can prevent the return-map
    // Newton solve from converging. Unless the user maps it explicitly, cold-start it at zero: skip
    // the gatherer here and let the executor seed a base-shaped zero (broadcast over the batch).
    if (order == 0 && contains(model.output_names(), vname) && !contains(explicit_inputs, vname))
    {
      mooseInfo("NEML2 input '",
                vname,
                "' is also a model output (an in-place-updated unknown), so it is cold-started at "
                "zero on every evaluation instead of gathered from its stale output material. To "
                "supply an explicit initial guess instead, map it via 'inputs'/'moose_inputs'.");
      continue;
    }

    const auto & base_shape = in_shapes.at(vname);
    const auto mtype = shapeToMooseType(base_shape);
    if (mtype.empty())
      mooseError(
          "NEML2 input variable ", vname, " has a base shape not yet mapped to a MOOSE type.");

    _inputs.push_back(
        {base, inferMOOSEIOType(base, base_shape.empty()), mtype, static_cast<std::size_t>(order)});
  }

  // User-specified mapping (overrides default mapping)
  const auto [input_types, inputs] =
      getInputParameterMapping<NEML2Utils::MOOSEIOType, std::string>("input_types", "inputs");

  for (auto i : index_range(inputs))
  {
    const auto base_i = parseLag(inputs[i]).first;
    // Check if the input variable also appears in skip_input_variables
    if (contains(_skip_input_variables, base_i) || contains(_skip_input_variables, inputs[i]))
      paramError("skip_input_variables",
                 "The input variable ",
                 inputs[i],
                 " is listed in skip_input_variables, but it also appears in inputs. Please "
                 "remove it from either list.");
    // Check if the input variable exists in the NEML2 model
    if (!contains(model.input_names(), inputs[i]))
      paramError("inputs", "The neml2 input variable ", inputs[i], " does not exist.");
    // Check if the input variable is already gathered by a custom kernel
    if (contains(kernels, inputs[i]))
      paramError("inputs",
                 "The input variable ",
                 inputs[i],
                 " is listed in inputs, but it also appears in input_kernels. Please "
                 "remove it from either list.");
    // Check if the input variable is stateful and manage_state_advance is true
    if (getParam<bool>("manage_state_advance") && parseLag(inputs[i]).second > 0)
      paramError("inputs",
                 "The input variable ",
                 inputs[i],
                 " is listed in inputs, but it is an old (stateful) variable and "
                 "manage_state_advance is true. Please remove it from inputs, or set "
                 "manage_state_advance to false.");

    // Get the existing mapping for this neml2 input variable and override its MOOSE type
    for (auto & input : _inputs)
      if (input.name == base_i)
      {
        input.moose_type = input_types[i];
        break;
      }
  }
}

void
NEML2Action::setupOutputMappings(const NEML2ModelHandle & model)
{
  if (!getParam<bool>("auto_output"))
    return;

  const auto out_shapes = shapeMap(model.output_names(), model.output_base_shapes());

  for (const auto & oname : model.output_names())
  {
    const auto mtype = shapeToMooseType(out_shapes.at(oname));
    if (mtype.empty())
      mooseError(
          "NEML2 output variable ", oname, " has a base shape not yet mapped to a MOOSE type.");
    _outputs.push_back({oname, NEML2Utils::MOOSEIOType::MATERIAL, mtype, /*history_order=*/0});
  }
}

void
NEML2Action::setupDerivativeMappings(const NEML2ModelHandle & model)
{
  const auto derivs = getParam<std::vector<std::vector<std::string>>>("derivatives");
  const auto in_shapes = shapeMap(model.input_names(), model.input_base_shapes());
  const auto out_shapes = shapeMap(model.output_names(), model.output_base_shapes());

  for (auto i : index_range(derivs))
  {
    if (derivs[i].size() != 2 && derivs[i].size() != 3)
      paramError("derivatives",
                 "Each entry in derivatives must have 2 elements (output, input) or 3 "
                 "(output, input, alias).");

    const auto & y = derivs[i][0];
    const auto & x = derivs[i][1];
    if (!contains(model.output_names(), y))
      paramError("derivatives", "The NEML2 output variable ", y, " does not exist.");
    if (!contains(model.input_names(), x))
      paramError("derivatives", "The NEML2 input variable ", x, " does not exist.");

    // The derivative block's base shape is the concatenation of the output and input base shapes.
    std::vector<int64_t> dshape = out_shapes.at(y);
    const auto & xs = in_shapes.at(x);
    dshape.insert(dshape.end(), xs.begin(), xs.end());
    const auto mtype = shapeToMooseType(dshape);
    if (mtype.empty())
      mooseError("The NEML2 derivative of ",
                 y,
                 " with respect to ",
                 x,
                 " has a base shape not yet mapped to a MOOSE type.");

    // An optional third element aliases the derivative to a custom material property name.
    const MaterialPropertyName deriv_name = derivs[i].size() == 3
                                                ? MaterialPropertyName(derivs[i][2])
                                                : derivativePropertyNameFirst(y, x);
    _derivs.push_back({deriv_name, y, x, mtype});
  }
}

std::string
NEML2Action::resolveParameterName(
    const std::string & user_name,
    const std::map<std::string, std::vector<int64_t>> & param_shapes) const
{
  std::vector<std::string> param_names;
  for (const auto & [p, s] : param_shapes)
    param_names.push_back(p);

  if (contains(param_names, user_name))
    return user_name;

  // Accept an unambiguous trailing ".<user_name>" suffix (e.g. "E" -> "model.E").
  std::vector<std::string> matches;
  const std::string suffix = "." + user_name;
  for (const auto & p : param_names)
    if (p.size() > suffix.size() && p.compare(p.size() - suffix.size(), suffix.size(), suffix) == 0)
      matches.push_back(p);

  if (matches.size() == 1)
    return matches[0];

  std::string available;
  for (const auto & p : param_names)
    available += (available.empty() ? "" : ", ") + p;
  if (matches.size() > 1)
  {
    std::string m;
    for (const auto & x : matches)
      m += (m.empty() ? "" : ", ") + x;
    mooseError("The NEML2 model parameter name '",
               user_name,
               "' is ambiguous; it matches multiple registered parameters: ",
               m,
               ". Use the fully-qualified name.");
  }
  mooseError("The NEML2 model parameter '",
             user_name,
             "' does not exist. Available model parameters: ",
             available);
}

void
NEML2Action::setupParameterMappings(const NEML2ModelHandle & model)
{
  const auto [param_types, params] = getInputParameterMapping<NEML2Utils::MOOSEIOType, std::string>(
      "parameter_types", "parameters");
  const auto & pshapes = model.parameter_base_shapes();

  for (auto i : index_range(params))
  {
    const auto qn = resolveParameterName(params[i], pshapes);
    const auto mtype = shapeToMooseType(pshapes.at(qn));
    if (mtype.empty())
      mooseError(
          "The NEML2 model parameter ", qn, " has a base shape not yet mapped to a MOOSE type.");
    _params.push_back({params[i], qn, param_types[i], mtype});
  }
}

void
NEML2Action::setupParameterDerivativeMappings(const NEML2ModelHandle & model)
{
  const auto derivs = getParam<std::vector<std::vector<std::string>>>("parameter_derivatives");
  const auto out_shapes = shapeMap(model.output_names(), model.output_base_shapes());
  const auto & pshapes = model.parameter_base_shapes();

  for (auto i : index_range(derivs))
  {
    if (derivs[i].size() != 2 && derivs[i].size() != 3)
      paramError("parameter_derivatives",
                 "Each entry in parameter_derivatives must have 2 elements (output, parameter) "
                 "or 3 (output, parameter, alias).");

    const auto & y = derivs[i][0];
    const auto & x_user = derivs[i][1];
    if (!contains(model.output_names(), y))
      paramError("parameter_derivatives", "The NEML2 output variable ", y, " does not exist.");
    const auto x = resolveParameterName(x_user, pshapes);

    // The derivative block's base shape is the concatenation of the output and parameter base
    // shapes.
    std::vector<int64_t> dshape = out_shapes.at(y);
    const auto & xs = pshapes.at(x);
    dshape.insert(dshape.end(), xs.begin(), xs.end());
    const auto mtype = shapeToMooseType(dshape);
    if (mtype.empty())
      mooseError("The NEML2 derivative of ",
                 y,
                 " with respect to model parameter ",
                 x,
                 " has a base shape not yet mapped to a MOOSE type.");

    // By default the material-property name uses the user-written parameter name (the qualified
    // name drives the NEML2-side parameter derivative); an optional third element aliases it.
    const MaterialPropertyName deriv_name = derivs[i].size() == 3
                                                ? MaterialPropertyName(derivs[i][2])
                                                : derivativePropertyNameFirst(y, x_user);
    _param_derivs.push_back({deriv_name, y, x, mtype});
  }
}

void
NEML2Action::checkStatefulConsistency(const NEML2ModelHandle & model) const
{
  // Render a list of variable names for diagnostics.
  auto names_list = [](const std::vector<std::string> & names)
  {
    std::string s;
    for (const auto & n : names)
      s += (s.empty() ? "" : ", ") + n;
    return s;
  };

  // Guard 1: every variable named in 'initialize_outputs' must be an actual model output. Output
  // retrievers (which carry the initialization value) are only created for model outputs, so a name
  // that is not an output silently has no declarer and crashes during stateful initialization.
  for (const auto & pair : _initialize_output_values)
  {
    const std::string out_name = pair.first;
    if (!contains(model.output_names(), out_name))
      paramError("initialize_outputs",
                 "'",
                 out_name,
                 "' is not an output of the NEML2 model and therefore cannot be initialized. "
                 "Available model outputs are: ",
                 names_list(model.output_names()),
                 ".");
  }

  // Guard 2: an old (stateful) material input 'var~N' requires the model to either take 'var' as a
  // current input or produce it as an output. MOOSE sources the old value from the material
  // property declared either by another material (when 'var' is also a current model input, e.g.
  // strain provided by the mechanics) or by this model's output retriever (when 'var' is a model
  // output). If the model does neither, nothing declares the property whose old value is requested,
  // and MOOSE segfaults during stateful material property initialization. The common offender is a
  // state variable pruned from the top-level outputs because a downstream model consumes it (e.g.
  // GeneralElasticity reads 'orientation'); the fix is to add it to the model's
  // 'additional_outputs'.
  for (const auto & input : _inputs)
    if (input.history_order > 0 && input.moose_type == NEML2Utils::MOOSEIOType::MATERIAL &&
        !contains(model.input_names(), input.name) && !contains(model.output_names(), input.name))
      mooseError(
          "The NEML2 model takes the old value of '",
          input.name,
          "' (",
          lagName(input.name, input.history_order),
          ") as an input, but the model neither takes '",
          input.name,
          "' as a current input nor produces it as an output, so MOOSE has no source for its "
          "old value. If '",
          input.name,
          "' is a state variable, add it to the model's 'additional_outputs' in the NEML2 "
          "input file so that the model produces it. Model inputs: ",
          names_list(model.input_names()),
          "; model outputs: ",
          names_list(model.output_names()),
          ".");
}

void
NEML2Action::resolveAndValidateEvaluationDomains()
{
  if (_domains_resolved)
    return;
  _domains_resolved = true;

  if (_boundary.empty() && _interface.empty())
    return;

  mooseAssert(_mesh, "Mesh must exist before resolving NEML2 evaluation domains");
  const auto & mesh = *_mesh;
  const auto & mesh_base = mesh.getMesh();
  const auto & bnd_info = mesh_base.get_boundary_info();

  // Step 1: determine the NEML2 domain D: 'block', or all mesh subdomains when 'block' is empty or
  // contains 'ANY_BLOCK_ID'.
  std::set<SubdomainID> domain_blocks;
  if (_block.empty() || std::find(_block.begin(), _block.end(), "ANY_BLOCK_ID") != _block.end())
    domain_blocks = mesh.meshSubdomains();
  else
  {
    for (const auto & blk_name : _block)
      if (!MooseUtils::isDigits(blk_name) && !MooseMeshUtils::hasSubdomainName(mesh_base, blk_name))
        paramError("block", "Subdomain '", blk_name, "' does not exist in the mesh.");
    const auto ids = mesh.getSubdomainIDs(_block);
    domain_blocks.insert(ids.begin(), ids.end());
  }
  const auto in_domain = [&](const SubdomainID sid) { return domain_blocks.count(sid) > 0; };

  // Step 2: check the keywords and take them out of the parameter lists.
  // Both keywords are relative to the NEML2 domain, whose boundary can lie inside the mesh:
  // 'boundary' takes 'ANY_DOMAIN_BOUNDARY_ID' and 'interface' 'ANY_DOMAIN_INTERNAL_BOUNDARY_ID'.
  // 'ANY_BOUNDARY_ID' would suggest every sideset of the mesh, so neither parameter accepts it.
  const auto contains = [](const std::vector<BoundaryName> & names, const std::string & keyword)
  { return std::find(names.begin(), names.end(), keyword) != names.end(); };
  const auto reject_other_keywords = [&](const std::string & param,
                                         const std::vector<BoundaryName> & names,
                                         const std::string & own_keyword,
                                         const std::string & selection)
  {
    for (const std::string keyword :
         {"ANY_BOUNDARY_ID", "ANY_DOMAIN_BOUNDARY_ID", "ANY_DOMAIN_INTERNAL_BOUNDARY_ID"})
      if (keyword != own_keyword && contains(names, keyword))
        paramError(param,
                   "'",
                   keyword,
                   "' is not accepted in '",
                   param,
                   "'; use '",
                   own_keyword,
                   "' to select every ",
                   selection,
                   ".");
  };
  reject_other_keywords("boundary",
                        _boundary,
                        "ANY_DOMAIN_BOUNDARY_ID",
                        "sideset on the boundary of the NEML2 domain");
  reject_other_keywords("interface",
                        _interface,
                        "ANY_DOMAIN_INTERNAL_BOUNDARY_ID",
                        "internal interface of the NEML2 domain");
  // A selection rule ('ANY_DOMAIN_BOUNDARY_ID' or 'ANY_DOMAIN_INTERNAL_BOUNDARY_ID') is not a
  // sideset name. Remove it so that '_boundary' and '_interface' hold only sideset names; the
  // sidesets the rule selects are appended in step 5. Returns whether the rule was present.
  const auto separate_selection_rule_from_names =
      [](std::vector<BoundaryName> & names, const std::string & rule)
  {
    const auto it = std::remove(names.begin(), names.end(), rule);
    const bool found = it != names.end();
    names.erase(it, names.end());
    return found;
  };
  const bool expand_boundary =
      separate_selection_rule_from_names(_boundary, "ANY_DOMAIN_BOUNDARY_ID");
  const bool expand_interface =
      separate_selection_rule_from_names(_interface, "ANY_DOMAIN_INTERNAL_BOUNDARY_ID");

  // Step 3: collect the candidate sidesets to classify. A keyword may select any sideset of the
  // mesh, so all of them are candidates when one is present; otherwise only the named ones are.
  std::set<BoundaryID> candidate_set;
  if (expand_boundary || expand_interface)
    candidate_set = mesh.meshSidesetIds();

  // Sidesets listed by name keep the role they are listed under; a keyword only adds the others.
  // Check that each named sideset exists and record it.
  std::set<BoundaryID> explicit_ids;
  const auto collect_explicit_ids =
      [&](const std::string & param, const std::vector<BoundaryName> & names)
  {
    for (const auto & bname : names)
    {
      if (bname.empty() ||
          (!MooseUtils::isDigits(bname) && !MooseMeshUtils::hasBoundaryName(mesh_base, bname)))
        paramError(param, "Sideset '", bname, "' does not exist in the mesh.");
      const auto bid = mesh.getBoundaryID(bname);
      if (!mesh.meshBoundaryIds().count(bid))
        paramError(param, "Sideset '", bname, "' does not exist in the mesh.");
      candidate_set.insert(bid);
      explicit_ids.insert(bid);
    }
  };
  collect_explicit_ids("boundary", _boundary);
  collect_explicit_ids("interface", _interface);

  // Index the candidates so per-sideset data can live in flat vectors.
  const std::vector<BoundaryID> candidate_bids(candidate_set.begin(), candidate_set.end());
  std::map<BoundaryID, std::size_t> bid_to_idx;
  for (const auto i : index_range(candidate_bids))
    bid_to_idx[candidate_bids[i]] = i;

  // Step 4: find which cases the sides of each candidate sideset fall into.
  // Cases of a side relative to D, numbered as in the NEML2 syntax documentation. Each is one bit
  // so a sideset's cases combine across ranks by bitwise OR.
  enum SideCase : unsigned char
  {
    EXTERNAL_BOUNDARY = 1 << 0,  // case 1: owner in D, no neighbor
    SUBDOMAIN_BOUNDARY = 1 << 1, // case 2: owner in D, neighbor outside D
    INTERNAL = 1 << 2,           // case 3: owner and neighbor both in D
    REVERSED = 1 << 3,           // case 4: owner outside D, neighbor in D
    OUTSIDE = 1 << 4             // not a case: owner outside D, neighbor absent or outside D
  };
  // Bitwise OR of the SideCase values found on each candidate sideset
  std::vector<unsigned char> side_cases(candidate_bids.size(), 0);
  // Whether a sideset needs the per-side inspection below
  std::vector<bool> needs_side_loop(candidate_bids.size(), false);
  bool any_needs_side_loop = false;

  // Step 4a: classify from the blocks connected to each sideset, which the mesh already stores on
  // every rank. 'primary' blocks own sides of the sideset; 'secondary' blocks hold their neighbors.
  for (const auto i : index_range(candidate_bids))
  {
    const auto bid = candidate_bids[i];
    const auto primary_blocks = mesh.getBoundaryConnectedBlocks(bid);
    const auto secondary_blocks = mesh.getBoundaryConnectedSecondaryBlocks(bid);

    bool any_primary_in_d = false;
    bool any_primary_outside_d = false;
    for (const auto sid : primary_blocks)
      if (in_domain(sid))
        any_primary_in_d = true;
      else
        any_primary_outside_d = true;

    bool any_secondary_in_d = false;
    for (const auto sid : secondary_blocks)
      if (in_domain(sid))
        any_secondary_in_d = true;

    // No side touches D: no cases.
    if (!any_primary_in_d && !any_secondary_in_d)
      continue;
    // Every owner is outside D and some neighbor is inside: the sideset has a REVERSED side.
    else if (!any_primary_in_d && any_secondary_in_d)
      side_cases[i] |= REVERSED;
    // No side has a neighbor: the sides owned in D are EXTERNAL_BOUNDARY, the others OUTSIDE.
    else if (any_primary_in_d && secondary_blocks.empty())
    {
      side_cases[i] |= EXTERNAL_BOUNDARY;
      if (any_primary_outside_d)
        side_cases[i] |= OUTSIDE;
    }
    // Some owner in D and some neighbor exist, but the block sets do not say which owner pairs with
    // which neighbor, or whether some sides have no neighbor; the sides may mix
    // EXTERNAL_BOUNDARY, SUBDOMAIN_BOUNDARY, INTERNAL, and OUTSIDE.
    else
    {
      needs_side_loop[i] = true;
      any_needs_side_loop = true;
    }
  }

  // Step 4b: classify the sidesets step 4a could not by inspecting each of their sides. This
  // completes step 4a rather than rechecking it: sidesets classified there are skipped. Each rank
  // inspects only the sides of elements it owns, so the results are combined across ranks.
  if (any_needs_side_loop)
  {
    for (const auto & [elem_id, side, bid] : bnd_info.build_side_list())
    {
      const auto it = bid_to_idx.find(bid);
      if (it == bid_to_idx.end() || !needs_side_loop[it->second])
        continue;
      const Elem * const elem = mesh_base.elem_ptr(elem_id);
      if (!elem->active() || elem->processor_id() != _app.processor_id())
        continue;

      const bool elem_in_d = in_domain(elem->subdomain_id());
      const Elem * const neighbor = elem->neighbor_ptr(side);
      auto & cases = side_cases[it->second];
      if (!neighbor)
        cases |= elem_in_d ? EXTERNAL_BOUNDARY : OUTSIDE;
      else
      {
        mooseAssert(neighbor != libMesh::remote_elem,
                    "Active local element neighbor must be ghosted");
        const bool neighbor_in_d = in_domain(neighbor->subdomain_id());
        if (elem_in_d && !neighbor_in_d)
          cases |= SUBDOMAIN_BOUNDARY;
        else if (elem_in_d && neighbor_in_d)
          cases |= INTERNAL;
        else if (!elem_in_d && neighbor_in_d)
          cases |= REVERSED;
        else
          cases |= OUTSIDE;
      }
    }
    _communicator.bitwise_or(side_cases);
  }

  const auto sideset_name = [&](const BoundaryID bid) -> BoundaryName
  {
    const auto & sname = bnd_info.get_sideset_name(bid);
    return sname.empty() ? BoundaryName(std::to_string(bid)) : BoundaryName(sname);
  };

  // Step 5: expand the keywords by appending the sidesets they select. Sidesets listed by name
  // keep the parameter they are listed under and are skipped. The appended sidesets are validated
  // with the named ones in step 6, which rejects a mixed or reversed sideset.
  const auto n_named_boundary = _boundary.size();
  const auto n_named_interface = _interface.size();
  for (const auto i : index_range(candidate_bids))
  {
    const auto bid = candidate_bids[i];
    if (explicit_ids.count(bid))
      continue;
    // ANY_DOMAIN_BOUNDARY_ID: every sideset with a side on the boundary of D. A REVERSED side is
    // selected too, so that step 6 reports it instead of the side being skipped silently.
    if (expand_boundary && (side_cases[i] & (EXTERNAL_BOUNDARY | SUBDOMAIN_BOUNDARY | REVERSED)))
      _boundary.push_back(sideset_name(bid));
    // ANY_DOMAIN_INTERNAL_BOUNDARY_ID: every remaining sideset with an INTERNAL side. 'else' keeps
    // the two keywords from selecting the same sideset.
    else if (expand_interface && (side_cases[i] & INTERNAL))
      _interface.push_back(sideset_name(bid));
    // Sidesets that do not touch D have no cases and are selected by neither keyword.
  }
  // Nothing appended: the keyword matched no sideset.
  if (expand_boundary && _boundary.size() == n_named_boundary)
    paramError("boundary",
               "'ANY_DOMAIN_BOUNDARY_ID' matched no sideset on the boundary of the NEML2 domain. "
               "Sides between a block of the domain and a block outside it are selected only if "
               "they belong to a sideset, such as one from SideSetsBetweenSubdomainsGenerator.");
  if (expand_interface && _interface.size() == n_named_interface)
    paramError("interface",
               "'ANY_DOMAIN_INTERNAL_BOUNDARY_ID' matched no sideset whose sides all have both "
               "elements in the NEML2 domain.");

  // Step 6: validate every selected sideset, whether named or appended by a keyword, against the
  // cases of its sides.
  std::set<BoundaryID> selected_boundary_ids;
  for (const auto & bname : _boundary)
  {
    const auto bid = mesh.getBoundaryID(bname);
    selected_boundary_ids.insert(bid);
    const auto cases = side_cases[libmesh_map_find(bid_to_idx, bid)];
    const bool has_bnd = cases & (EXTERNAL_BOUNDARY | SUBDOMAIN_BOUNDARY);
    const bool has_iface = cases & INTERNAL;
    const bool has_rev = cases & REVERSED;

    if (has_rev)
      paramError(
          "boundary",
          "Sideset '",
          bname,
          "' has a side owned by an element outside the NEML2 domain while its neighbor is inside "
          "the domain. MOOSE evaluates a boundary on the element that owns each side; use "
          "FlipSidesetGenerator to reverse the sideset.");
    // Sides whose two elements are both in the domain are accepted and evaluated on the owning
    // element only, as DomainUserObject does for 'boundaries', but only in a sideset listed by
    // name: the keyword selects the boundary of the domain.
    if (has_bnd && has_iface && !explicit_ids.count(bid))
      paramError("boundary",
                 "Sideset '",
                 bname,
                 "' contains both sides on the boundary of the NEML2 domain and sides whose two "
                 "elements are both in the domain, so 'ANY_DOMAIN_BOUNDARY_ID' cannot classify it; "
                 "list it explicitly in 'boundary' to evaluate every side on its owning element "
                 "only, or split it into separate sidesets.");
    if (!has_bnd && !has_iface)
      paramError("boundary",
                 "Sideset '",
                 bname,
                 "' has no sides owned by an element in the NEML2 domain.");
    // The sideset also extends beyond the NEML2 domain. Those sides have no batch entries, so an
    // object on the sideset reading a NEML2 output there would get no value.
    if (cases & OUTSIDE)
      paramInfo("boundary",
                "Sideset '",
                bname,
                "' extends beyond the NEML2 domain; no NEML2 output is computed on its sides "
                "outside the domain.");
  }

  for (const auto & bname : _interface)
  {
    const auto bid = mesh.getBoundaryID(bname);
    if (selected_boundary_ids.count(bid))
      paramError("interface",
                 "Sideset '",
                 bname,
                 "' cannot be selected in both 'boundary' and 'interface'.");

    const auto cases = side_cases[libmesh_map_find(bid_to_idx, bid)];
    const bool has_ext = cases & EXTERNAL_BOUNDARY;
    const bool has_sub = cases & SUBDOMAIN_BOUNDARY;
    const bool has_iface = cases & INTERNAL;
    const bool has_rev = cases & REVERSED;

    if (has_ext)
      paramError("interface",
                 "Sideset '",
                 bname,
                 "' contains an external side, but interface boundaries must contain neighbors; "
                 "use 'boundary' instead.");
    if (has_sub || has_rev)
      paramError("interface",
                 "Sideset '",
                 bname,
                 "' has a side whose other element is outside the NEML2 domain; use 'boundary' for "
                 "the edge of a block-restricted domain.");
    if (!has_iface)
      paramError("interface",
                 "Sideset '",
                 bname,
                 "' has no internal interface sides in the NEML2 domain.");
  }
}

void
NEML2Action::printSummary() const
{
  if (!_app.parameters().have_parameter<bool>("parse_neml2_only"))
    return;

  // Save formatting of the output stream so that we can restore it later
  const auto flags = _console.flags();

  // Default width for the summary
  const int width = 79;

  _console << std::endl;
  _console << COLOR_CYAN << std::setw(width) << std::setfill('*') << std::left
           << "NEML2 MATERIAL MODEL SUMMARY BEGIN " << std::setfill(' ') << COLOR_DEFAULT
           << std::endl;

  // Metadata
  _console << "NEML2 input file location: " << fname() << std::endl;
  _console << "NEML2 action path:         " << parameters().blockFullpath() << std::endl;

  // List inputs and outputs of the model
  _console << COLOR_CYAN << std::setw(width) << std::setfill('-') << std::left
           << "Material model structure " << std::setfill(' ') << COLOR_DEFAULT << std::endl;
  _console << "NEML2 model inputs:" << std::endl;
  for (const auto & iname : _model->input_names())
    _console << "  - " << iname << std::endl;
  _console << "NEML2 model outputs:" << std::endl;
  for (const auto & oname : _model->output_names())
    _console << "  - " << oname << std::endl;

  // List transfer between MOOSE and NEML2
  if (!_app.parameters().get<bool>("parse_neml2_only"))
  {
    _console << COLOR_CYAN << std::setw(width) << std::setfill('-') << std::left
             << "Transfer between MOOSE and NEML2 " << std::setfill(' ') << COLOR_DEFAULT
             << std::endl;

    _console << "MOOSE --> NEML2" << std::endl;

    // List input transfer, MOOSE -> NEML2
    for (const auto & input : _inputs)
      _console << "  - " << (input.history_order > 0 ? ("(old) " + input.name) : input.name) << " ("
               << NEML2Utils::stringify(input.moose_type) << ")" << std::endl;

    _console << "MOOSE <-- NEML2" << std::endl;

    // List output transfer, NEML2 -> MOOSE
    for (const auto & output : _outputs)
      _console << "  - " << output.name << std::endl;

    // List derivative transfer, NEML2 -> MOOSE
    for (const auto & deriv : _derivs)
      _console << "  - " << deriv.name << std::endl;
  }

  _console << COLOR_CYAN << std::setw(width) << std::setfill('*') << std::left
           << "NEML2 MATERIAL MODEL SUMMARY END " << std::setfill(' ') << COLOR_DEFAULT << std::endl
           << std::endl;

  // Restore the formatting of the output stream
  _console.flags(flags);
}

std::size_t
NEML2Action::getLongestMOOSEName() const
{
  std::size_t max_moose_name_length = 0;
  for (const auto & input : _inputs)
  {
    auto n = input.name.size();
    if (input.history_order > 0)
      n += 6; // 6 is the length of "(old) "
    max_moose_name_length = std::max(max_moose_name_length, n);
  }
  for (const auto & output : _outputs)
    max_moose_name_length = std::max(max_moose_name_length, output.name.size());
  for (const auto & deriv : _derivs)
    max_moose_name_length = std::max(max_moose_name_length, deriv.name.size());
  return max_moose_name_length;
}

bool
NEML2Action::producesProperty(const MaterialPropertyName & name) const
{
  for (const auto & out : _outputs)
    if (out.name == name)
      return true;
  for (const auto & deriv : _derivs)
    if (deriv.name == name)
      return true;
  for (const auto & pderiv : _param_derivs)
    if (pderiv.name == name)
      return true;
  return false;
}
#endif // NEML2_ENABLED
