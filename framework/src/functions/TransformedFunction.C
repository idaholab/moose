//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "TransformedFunction.h"

registerMooseObject("MooseApp", TransformedFunction);

InputParameters
TransformedFunction::validParams()
{
  InputParameters params = Function::validParams();
  params += FunctionParserUtils<false>::validParams();
  params.addClassDescription(
      "Evaluates a function at coordinates and time given by parsed expressions, and applies a "
      "parsed expression to the result.");
  params.addRequiredParam<FunctionName>("function",
                                        "The function f evaluated at the transformed coordinates");
  for (const std::string coord : {"x", "y", "z", "t"})
    params.addParam<std::string>(coord + "_transform",
                                 coord,
                                 "Expression in x, y, z, and t giving the " + coord +
                                     " argument at which 'function' is evaluated");
  params.addParam<std::string>(
      "expression",
      "f",
      "Expression in x, y, z, t, and f giving the value of this function, where f is the value "
      "of 'function' at the transformed coordinates");
  params.addParam<std::vector<std::string>>(
      "constant_names", {}, "Names of constants used in the parsed expressions");
  params.addParam<std::vector<std::string>>(
      "constant_expressions",
      {},
      "Values of the constants in 'constant_names' (can be FParser expressions)");
  return params;
}

TransformedFunction::TransformedFunction(const InputParameters & parameters)
  : Function(parameters),
    FunctionInterface(this),
    FunctionParserUtils<false>(parameters),
    _function(getFunction("function"))
{
  const std::vector<std::string> coords = {"x", "y", "z", "t"};
  for (const auto k : index_range(coords))
    setupParser(coords[k] + "_transform", coords, _transforms[k], _transform_derivatives[k]);

  setupParser("expression", {"x", "y", "z", "t", "f"}, _expression, _expression_derivatives);
}

void
TransformedFunction::setupParser(const std::string & param_name,
                                 const std::vector<std::string> & variables,
                                 SymFunctionPtr & parser,
                                 std::vector<SymFunctionPtr> & derivatives)
{
  parser = std::make_shared<SymFunction>();
  parsedFunctionSetup(parser,
                      getParam<std::string>(param_name),
                      MooseUtils::join(variables, ","),
                      getParam<std::vector<std::string>>("constant_names"),
                      getParam<std::vector<std::string>>("constant_expressions"),
                      comm());

  derivatives.resize(variables.size());
  for (const auto j : index_range(variables))
  {
    derivatives[j] = std::make_shared<SymFunction>(*parser);
    if (derivatives[j]->AutoDiff(variables[j]) != -1)
      paramError(
          param_name, "Failed to differentiate the expression with respect to ", variables[j]);
    functionsOptimize(derivatives[j]);
  }
}

Real
TransformedFunction::value(Real t, const Point & p) const
{
  // Arguments of G; the transforms only read the leading (x, y, z, t)
  std::vector<Real> args = {p(0), p(1), p(2), t, 0.0};

  std::array<Real, 4> q;
  for (const auto k : index_range(q))
    q[k] = FunctionParserUtils<false>::evaluate(_transforms[k], args, name());

  args[4] = _function.value(q[3], Point(q[0], q[1], q[2]));
  return FunctionParserUtils<false>::evaluate(_expression, args, name());
}

ADReal
TransformedFunction::value(const ADReal & t, const ADPoint & p) const
{
  const std::array<const ADReal *, 4> in = {&p(0), &p(1), &p(2), &t};

  // Arguments of G; the transforms only read the leading (x, y, z, t)
  std::vector<Real> args = {MetaPhysicL::raw_value(p(0)),
                            MetaPhysicL::raw_value(p(1)),
                            MetaPhysicL::raw_value(p(2)),
                            MetaPhysicL::raw_value(t),
                            0.0};

  // Chain rule through the transforms: dQ_k = sum_j (dQ_k/dq_j) dq_j
  std::array<ADReal, 4> q;
  for (const auto k : index_range(q))
  {
    q[k] = FunctionParserUtils<false>::evaluate(_transforms[k], args, name());
    for (const auto j : index_range(in))
      q[k].derivatives() +=
          FunctionParserUtils<false>::evaluate(_transform_derivatives[k][j], args, name()) *
          in[j]->derivatives();
  }

  const ADReal f = _function.value(q[3], ADPoint(q[0], q[1], q[2]));
  args[4] = MetaPhysicL::raw_value(f);

  // Chain rule through G: dg = sum_j (dG/dq_j) dq_j + (dG/df) df
  ADReal g = FunctionParserUtils<false>::evaluate(_expression, args, name());
  g.derivatives() = FunctionParserUtils<false>::evaluate(_expression_derivatives[4], args, name()) *
                    f.derivatives();
  for (const auto j : index_range(in))
    g.derivatives() +=
        FunctionParserUtils<false>::evaluate(_expression_derivatives[j], args, name()) *
        in[j]->derivatives();

  return g;
}

std::array<Real, 4>
TransformedFunction::coordinateDerivatives(Real t, const Point & p) const
{
  // Seed unit derivatives in x, y, z, t (indices 0-3) and read them back from the AD value
  ADPoint ad_p(p);
  ADReal ad_t(t);
  for (const auto i : make_range(3))
    Moose::derivInsert(ad_p(i).derivatives(), i, 1.0);
  Moose::derivInsert(ad_t.derivatives(), 3, 1.0);

  const ADReal g = value(ad_t, ad_p);
  return {g.derivatives()[0], g.derivatives()[1], g.derivatives()[2], g.derivatives()[3]};
}

RealGradient
TransformedFunction::gradient(Real t, const Point & p) const
{
  const auto d = coordinateDerivatives(t, p);
  return RealGradient(d[0], d[1], d[2]);
}

Real
TransformedFunction::timeDerivative(Real t, const Point & p) const
{
  return coordinateDerivatives(t, p)[3];
}
