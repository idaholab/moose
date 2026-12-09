//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMQuadPowerAux.h"
#include "Function.h"
#include "Receiver.h"
#include "QuadSubChannelMesh.h"
#include "SCM.h"

registerMooseObject("SubChannelApp", SCMQuadPowerAux);

InputParameters
SCMQuadPowerAux::validParams()
{
  InputParameters params = AuxKernel::validParams();
  params.addClassDescription(
      "Computes axial power rate (W/m) assigned to the fuel pins in a quadrilateral lattice "
      "arrangement");
  params.addRequiredParam<std::vector<PostprocessorName>>(
      "power",
      "The postprocessors or Reals to use for the total power of each assembly [W]: one for a "
      "single assembly, or one per assembly of a core in assembly order");
  params.addRequiredParam<std::vector<std::string>>(
      "filename",
      "Names of the radial power profile .txt files (each a single column) [UnitLess]: one shared "
      "by all assemblies, or one per assembly of a core in assembly order");
  params.addParam<FunctionName>(
      "axial_heat_rate",
      "1.0",
      "Axial shape of the heat rate as a function of the distance from the start of the "
      "heated section [Unitless]. Its magnitude does not matter because each pin is "
      "rescaled to its assigned power");
  params.addParam<bool>(
      "verbose", false, "Print the per-pin power correction every time it is computed");
  return params;
}

SCMQuadPowerAux::SCMQuadPowerAux(const InputParameters & parameters)
  : AuxKernel(parameters),
    _quadMesh(SCM::getConstMesh<QuadSubChannelMesh>(_mesh)),
    _filename(getParam<std::vector<std::string>>("filename")),
    _axial_heat_rate(getFunction("axial_heat_rate")),
    _verbose(getParam<bool>("verbose")),
    _assembly_id_index(_mesh.getMesh().has_elem_integer("assembly_id")
                           ? _mesh.getMesh().get_elem_integer_index("assembly_id")
                           : libMesh::invalid_uint)
{
  const auto n_assemblies = _quadMesh.getNumAssemblies();
  const auto n_power = coupledPostprocessors("power");
  if (n_power != n_assemblies)
    paramError("power", "Give one power per assembly; the mesh has ", n_assemblies, " assemblies.");
  for (const auto k : make_range(n_power))
    _power.push_back(&getPostprocessorValue("power", k));
  if (_filename.size() != 1 && _filename.size() != n_assemblies)
    paramError(
        "filename",
        "Give one radial power profile for all assemblies or one per assembly; the mesh has ",
        n_assemblies,
        " assemblies.");

  if (processor_id() > 0)
    return;

  if (!_quadMesh.pinMeshExist())
    mooseError(name(), ": This object requires a pin mesh.");

  _power_dis.resize(n_assemblies);
  for (const auto k : make_range(n_assemblies))
  {
    const auto & filename = _filename[_filename.size() == 1 ? 0 : k];
    auto n_pins = _quadMesh.getNumOfPins(k);
    // Matrix sizing
    _power_dis[k].resize(n_pins, 1);
    _power_dis[k].setZero();

    Real vin;
    std::ifstream inFile;
    unsigned int numberoflines = 0;

    inFile.open(filename);
    if (!inFile)
      mooseError(name(), "unable to open file : ", filename);

    while (inFile >> vin)
      numberoflines += 1;

    if (inFile.fail() && !inFile.eof())
      mooseError(name(), " non numerical input at line : ", numberoflines);

    if (numberoflines != n_pins)
      mooseError(name(), " Radial profile file doesn't have correct size : ", n_pins);
    inFile.close();

    inFile.open(filename);
    int i(0);
    while (inFile >> vin)
    {
      _power_dis[k](i, 0) = vin;
      i++;
    }
    inFile.close();
    _console << " Power distribution matrix :\n" << _power_dis[k] << " \n";
  }
}

void
SCMQuadPowerAux::initialSetup()
{
  // q_prime uses the value the power postprocessor holds when this object executes, so it is
  // current only if the postprocessor executes before this object on the same flags. A
  // Receiver is filled by a transfer instead, so its execute_on does not set when it changes.
  for (const auto k : index_range(_power))
  {
    if (isDefaultPostprocessorValue("power", k))
      continue;
    const auto & power_pp = getUserObjectBaseByName(getPostprocessorName("power", k));
    if (dynamic_cast<const Receiver *>(&power_pp))
      continue;
    if (!power_pp.getExecuteOnEnum().isValueSet(getExecuteOnEnum()))
      paramWarning("power",
                   "The power postprocessor does not execute on every execute_on flag of this "
                   "object, so q_prime may use a lagged power");
    if (power_pp.getParam<bool>("force_postaux"))
      paramWarning("power",
                   "The power postprocessor sets force_postaux, so it executes after this object "
                   "and q_prime uses a lagged power");
  }

  timestepSetup();
}

void
SCMQuadPowerAux::timestepSetup()
{
  // The axial power shape may depend on time, and the time is advanced before this is called
  _shape_integral.resize(_quadMesh.getNumAssemblies());
  for (const auto k : index_range(_shape_integral))
    computeShapeIntegral(k);
}

void
SCMQuadPowerAux::computeShapeIntegral(const unsigned int k)
{
  if (processor_id() > 0)
    return;

  auto n_pins = _quadMesh.getNumOfPins(k);
  auto nz = _quadMesh.getNumOfAxialCells(k);
  auto z_grid = _quadMesh.getZGrid(k);
  auto heated_length = _quadMesh.getHeatedLength(k);
  auto unheated_length_entry = _quadMesh.getHeatedLengthEntry(k);

  _shape_integral[k].resize(n_pins, 1);
  _shape_integral[k].setZero();
  for (const auto iz : make_range(1u, nz + 1))
  {
    // Compute axial location of nodes.
    auto z2 = z_grid[iz];
    auto z1 = z_grid[iz - 1];
    if (MooseUtils::absoluteFuzzyGreaterThan(z2, unheated_length_entry) &&
        MooseUtils::absoluteFuzzyLessThan(z1, unheated_length_entry + heated_length))
    {
      // cycle through pins
      for (const auto i_pin : make_range(n_pins))
      {
        // Evaluate the axial shape at this pin's nodes, where computeValue() assigns q_prime and
        // the solver integrates it, so the correction also holds for shapes that vary between pins
        const Point shift(0, 0, unheated_length_entry);
        auto heat1 =
            _axial_heat_rate.value(_t, Point(*_quadMesh.getPinNode(i_pin, iz - 1, k) - shift));
        auto heat2 = _axial_heat_rate.value(_t, Point(*_quadMesh.getPinNode(i_pin, iz, k) - shift));

        // Compute the height of this element.
        auto dz = z2 - z1;

        // calculation of power for the first heated segment if nodes don't align
        if (MooseUtils::absoluteFuzzyGreaterThan(z2, unheated_length_entry) &&
            MooseUtils::absoluteFuzzyLessThan(z1, unheated_length_entry))
        {
          heat1 = 0.0;
        }

        // calculation of power for the last heated segment if nodes don't align
        if (MooseUtils::absoluteFuzzyGreaterThan(z2, unheated_length_entry + heated_length) &&
            MooseUtils::absoluteFuzzyLessThan(z1, unheated_length_entry + heated_length))
        {
          heat2 = 0.0;
        }

        _shape_integral[k](i_pin) += (heat1 + heat2) * dz / 2.0;
      }
    }
  }

  if (_verbose)
  {
    // The correction is the factor between q_prime and the uncorrected average linear heat
    // rate of each pin, the pin power over the heated length
    Eigen::MatrixXd correction = Eigen::MatrixXd::Zero(n_pins, 1);
    for (const auto i_pin : make_range(n_pins))
      if (_shape_integral[k](i_pin) != 0.0)
        correction(i_pin) = heated_length / _shape_integral[k](i_pin);
    _console << "###########################################" << std::endl;
    _console << "Aux Power correction vector :\n" << correction << " \n";
  }
}

Real
SCMQuadPowerAux::computeValue()
{
  Point p = *_current_node;
  const auto k = nodeAssembly();
  auto heated_length = _quadMesh.getHeatedLength(k);
  auto unheated_length_entry = _quadMesh.getHeatedLengthEntry(k);
  Point p1(0, 0, unheated_length_entry);
  Point P = p - p1;

  /// assign power to the nodes located within the heated section
  if (MooseUtils::absoluteFuzzyGreaterEqual(p(2), unheated_length_entry) &&
      MooseUtils::absoluteFuzzyLessEqual(p(2), unheated_length_entry + heated_length))
  {
    auto i_pin = _quadMesh.getPinIndexFromPoint(p, k);
    // A pin with a zero axial shape receives no power
    if (_shape_integral[k](i_pin) == 0.0)
      return 0.0;
    // The power postprocessor is a dependency of this object, so it executes first on every
    // execute_on flag they share and holds its current value here
    const auto pin_power = *_power[k] * _power_dis[k](i_pin) / _power_dis[k].sum();
    // Dividing by the trapezoidal integral of the shape makes the trapezoidal integral of
    // q_prime over the pin, which the subchannel solver uses, equal the pin power
    return pin_power * _axial_heat_rate.value(_t, P) / _shape_integral[k](i_pin);
  }
  else
    return 0.0;
}

unsigned int
SCMQuadPowerAux::nodeAssembly()
{
  if (_assembly_id_index == libMesh::invalid_uint)
    return 0;
  // The elements of a node belong to one assembly, since the assemblies of a core do not touch
  const auto & elems = libmesh_map_find(_mesh.nodeToElemMap(), _current_node->id());
  return _mesh.elemPtr(elems.front())->get_extra_integer(_assembly_id_index);
}
