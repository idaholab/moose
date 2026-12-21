//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "Function.h"
#include "FunctionInterface.h"
#include "FunctionParserUtils.h"

/**
 * Evaluates g(x,y,z,t) = G(x, y, z, t, f(X, Y, Z, T)), where f is another Function and the
 * transformed coordinates X, Y, Z, T and the outer expression G are parsed expressions.
 * Derivatives are propagated through the transforms and G by the chain rule, so AD
 * evaluation does not require JIT compilation.
 */
class TransformedFunction : public Function,
                            protected FunctionInterface,
                            public FunctionParserUtils<false>
{
public:
  static InputParameters validParams();

  TransformedFunction(const InputParameters & parameters);

  using Function::value;
  virtual Real value(Real t, const Point & p) const override;
  virtual ADReal value(const ADReal & t, const ADPoint & p) const override;

  using Function::gradient;
  virtual RealGradient gradient(Real t, const Point & p) const override;

  using Function::timeDerivative;
  virtual Real timeDerivative(Real t, const Point & p) const override;

private:
  /// Parse the expression in parameter \p param_name and its derivatives with respect to each of
  /// \p variables
  void setupParser(const std::string & param_name,
                   const std::vector<std::string> & variables,
                   SymFunctionPtr & parser,
                   std::vector<SymFunctionPtr> & derivatives);

  /// Derivatives of this function with respect to (x, y, z, t)
  std::array<Real, 4> coordinateDerivatives(Real t, const Point & p) const;

  /// The function f evaluated at the transformed coordinates
  const Function & _function;

  /// Parsed transforms for X, Y, Z, T, as functions of (x, y, z, t)
  std::array<SymFunctionPtr, 4> _transforms;

  /// Derivatives of each transform with respect to x, y, z, t
  std::array<std::vector<SymFunctionPtr>, 4> _transform_derivatives;

  /// Parsed outer expression G(x, y, z, t, f)
  SymFunctionPtr _expression;

  /// Derivatives of G with respect to x, y, z, t, f
  std::vector<SymFunctionPtr> _expression_derivatives;
};
