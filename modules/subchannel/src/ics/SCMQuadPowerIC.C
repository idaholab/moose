//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "SCMQuadPowerIC.h"
#include "Function.h"
#include "Receiver.h"
#include "QuadSubChannelMesh.h"

using namespace std;
using namespace Eigen;

registerMooseObject("SubChannelApp", SCMQuadPowerIC);

InputParameters
SCMQuadPowerIC::validParams()
{
  InputParameters params = QuadSubChannelBaseIC::validParams();
  params.addClassDescription("Computes axial heat rate (W/m) assigned to the fuel pins in a square "
                             "lattice arrangement");
  // params.addRequiredParam<Real>("power", "The total power of the subassembly [W]");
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
  return params;
}

SCMQuadPowerIC::SCMQuadPowerIC(const InputParameters & params)
  : QuadSubChannelBaseIC(params),
    _filename(getParam<std::vector<std::string>>("filename")),
    _axial_heat_rate(getFunction("axial_heat_rate"))
{
  const auto n_assemblies = _mesh.getNumAssemblies();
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

  if (!_mesh.pinMeshExist())
    mooseError(name(), ": This object requires a pin mesh.");

  _power_dis.resize(n_assemblies);
  _pin_power_correction.resize(n_assemblies);
  for (const auto k : make_range(n_assemblies))
  {
    const auto & filename = _filename[_filename.size() == 1 ? 0 : k];
    auto n_pins = _mesh.getNumOfPins(k);

    _power_dis[k].resize(n_pins, 1);
    _power_dis[k].setZero();
    _pin_power_correction[k].resize(n_pins, 1);
    _pin_power_correction[k].setOnes();

    Real vin;
    ifstream inFile;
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
SCMQuadPowerIC::initialSetup()
{
  // A power postprocessor executes before initial conditions only if it executes on INITIAL;
  // otherwise it still holds its default of zero here. A Receiver is set by a transfer instead,
  // so its execute_on does not control its value.
  for (const auto k : index_range(_power))
    if (!isDefaultPostprocessorValue("power", k))
    {
      const auto & power_pp = getUserObjectBaseByName(getPostprocessorName("power", k));
      if (!dynamic_cast<const Receiver *>(&power_pp) &&
          !power_pp.getExecuteOnEnum().isValueSet(EXEC_INITIAL))
        paramError("power",
                   "The 'execute_on' parameter of the power postprocessor must include 'initial'");
    }

  if (processor_id() > 0)
    return;

  const auto n_assemblies = _mesh.getNumAssemblies();
  _ref_qprime.resize(n_assemblies);
  _ref_power.resize(n_assemblies);
  _estimate_power.resize(n_assemblies);
  for (const auto k : make_range(n_assemblies))
    computeAssemblyCorrection(k);
}

void
SCMQuadPowerIC::computeAssemblyCorrection(const unsigned int k)
{
  auto n_pins = _mesh.getNumOfPins(k);
  auto nz = _mesh.getNumOfAxialCells(k);
  auto z_grid = _mesh.getZGrid(k);
  auto heated_length = _mesh.getHeatedLength(k);
  auto unheated_length_entry = _mesh.getHeatedLengthEntry(k);

  // The power postprocessor executes on INITIAL before initial conditions are set up, so its
  // value is only available here, not in the constructor
  auto sum = _power_dis[k].sum();
  // full (100%) power of one pin [W]
  auto fpin_power = *_power[k] / sum;
  // actual pin power [W]
  _ref_power[k] = _power_dis[k] * fpin_power;
  // Convert the actual pin power to a linear heat rate [W/m]
  _ref_qprime[k] = _ref_power[k] / heated_length;

  _estimate_power[k].resize(n_pins, 1);
  _estimate_power[k].setZero();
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
        // Evaluate the axial shape at this pin's nodes, where value() assigns q_prime and the
        // solver integrates it, so the correction also holds for shapes that vary between pins
        const Point shift(0, 0, unheated_length_entry);
        auto heat1 = _axial_heat_rate.value(_t, Point(*_mesh.getPinNode(i_pin, iz - 1, k) - shift));
        auto heat2 = _axial_heat_rate.value(_t, Point(*_mesh.getPinNode(i_pin, iz, k) - shift));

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

        _estimate_power[k](i_pin) += _ref_qprime[k](i_pin) * (heat1 + heat2) * dz / 2.0;
      }
    }
  }
  // if a Pin has zero power (_ref_qprime(i_pin) = 0) then I need to avoid dividing by zero. I
  // divide by a wrong non-zero number which is not correct but this error doesn't mess things cause
  // _ref_qprime(i_pin) = 0.0
  auto total_power = 0.0;
  for (const auto i_pin : make_range(n_pins))
  {
    total_power += _estimate_power[k](i_pin);
    if (_estimate_power[k](i_pin) == 0.0)
      _estimate_power[k](i_pin) = 1.0;
  }
  // We need to correct the linear power assigned to the nodes of each pin
  // so that the total power calculated  by the trapezoidal rule agrees with the power assigned by
  // the user.
  _pin_power_correction[k] = _ref_power[k].cwiseQuotient(_estimate_power[k]);
  _console << "###########################################" << std::endl;
  _console << "Total power estimation by IC kernel before correction: " << total_power << " [W] "
           << std::endl;
  _console << "IC Power correction vector :\n" << _pin_power_correction[k] << " \n";
}

Real
SCMQuadPowerIC::value(const Point & p)
{
  const auto k = assembly();
  auto heated_length = _mesh.getHeatedLength(k);
  auto unheated_length_entry = _mesh.getHeatedLengthEntry(k);
  Point p1(0, 0, unheated_length_entry);
  Point P = p - p1;

  /// assign power to the nodes located within the heated section
  if (MooseUtils::absoluteFuzzyGreaterEqual(p(2), unheated_length_entry) &&
      MooseUtils::absoluteFuzzyLessEqual(p(2), unheated_length_entry + heated_length))
  {
    auto i_pin = _mesh.getPinIndexFromPoint(p, k);
    return _ref_qprime[k](i_pin) * _pin_power_correction[k](i_pin) * _axial_heat_rate.value(_t, P);
  }
  else
    return 0.0;
}
