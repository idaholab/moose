//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "CompositeEigenstrain.h"

registerMooseObject("SolidMechanicsApp", CompositeEigenstrain);

InputParameters
CompositeEigenstrain::validParams()
{
  InputParameters params =
      CompositeTensorBase<RankTwoTensor, ComputeEigenstrainBase>::validParams();
  params.addClassDescription("Assemble an Eigenstrain tensor from multiple tensor contributions "
                             "weighted by material properties");
  return params;
}

CompositeEigenstrain::CompositeEigenstrain(const InputParameters & parameters)
  : CompositeTensorBase<RankTwoTensor, ComputeEigenstrainBase>(parameters), _deigenstrain(_num_args)
{
  initializeDerivativeProperties(_base_name + "elastic_strain");

  for (const auto j : make_range(_num_args))
    _deigenstrain[j] = &declarePropertyDerivative<RankTwoTensor>(
        _eigenstrain_name, getVar("coupled_variables", j)->name());
}

void
CompositeEigenstrain::computeQpEigenstrain()
{
  // Define Eigenstrain (and fill in the derivatives of elastic strain with a prefactor of -1)
  computeQpTensorProperties(_eigenstrain, -1.0);

  // The eigenstrain derivatives are the elastic strain derivatives with the opposite sign
  for (const auto j : make_range(_num_args))
    (*_deigenstrain[j])[_qp] = -(*_dM[j])[_qp];
}
