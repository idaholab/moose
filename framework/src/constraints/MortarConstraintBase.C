//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "MortarConstraintBase.h"
#include "FEProblemBase.h"
#include "Assembly.h"
#include "MooseVariableFE.h"
#include "NonlinearSystemBase.h"
#include "NodalBCBase.h"

#include "libmesh/string_to_enum.h"

InputParameters
MortarConstraintBase::validParams()
{
  InputParameters params = Constraint::validParams();
  params += MortarConsumerInterface::validParams();
  params += TwoMaterialPropertyInterface::validParams();

  // Whether on a displaced or undisplaced mesh, coupling ghosting will only happen for
  // cross-interface elements
  params.addRelationshipManager("AugmentSparsityOnInterface",
                                Moose::RelationshipManagerType::COUPLING,
                                [](const InputParameters & obj_params, InputParameters & rm_params)
                                {
                                  rm_params.set<bool>("use_displaced_mesh") =
                                      obj_params.get<bool>("use_displaced_mesh");
                                  rm_params.set<BoundaryName>("secondary_boundary") =
                                      obj_params.get<BoundaryName>("secondary_boundary");
                                  rm_params.set<BoundaryName>("primary_boundary") =
                                      obj_params.get<BoundaryName>("primary_boundary");
                                  rm_params.set<SubdomainName>("secondary_subdomain") =
                                      obj_params.get<SubdomainName>("secondary_subdomain");
                                  rm_params.set<SubdomainName>("primary_subdomain") =
                                      obj_params.get<SubdomainName>("primary_subdomain");
                                  // The segment geometry depends on the nodal normals, which depend
                                  // on the point neighbors of the secondary elements. The option
                                  // requires the displaced mesh, on which the relationship manager
                                  // of MortarConsumerInterface ghosts the whole interface, so only
                                  // the coupling is added here.
                                  rm_params.set<bool>("ghost_point_neighbors") =
                                      obj_params.get<bool>("ghost_point_neighbors") ||
                                      obj_params.get<bool>("segment_geometry_derivatives");
                                  rm_params.set<bool>("ghost_higher_d_neighbors") =
                                      obj_params.get<bool>("ghost_higher_d_neighbors");
                                });

  // If the LM is ever a Lagrange variable, we will attempt to obtain its dof indices from the
  // process that owns the node. However, in order for the dof indices to get set for the Lagrange
  // variable, the process that owns the node needs to have local copies of any lower-d elements
  // that have the connected node. Note that the geometric ghosting done here is different than that
  // done by the AugmentSparsityOnInterface RM, even when ghost_point_neighbors is true. The latter
  // ghosts equal-manifold lower-dimensional secondary element point neighbors, their interior
  // parents, and their interface couplings. This ghosts lower-dimensional point neighbors of
  // higher-dimensional elements.
  // Neither is guaranteed to be a superset of the other. For instance ghosting of lower-d point
  // neighbors (AugmentSparsityOnInterface with ghost_point_neighbors = true) is only guaranteed to
  // ghost those lower-d point neighbors on *processes that own lower-d elements*. And you may have
  // a process that only owns higher-dimensional elements
  //
  // Note that in my experience it is only important for the higher-d lower-d point neighbors to be
  // ghosted when forming sparsity patterns and so I'm putting this here instead of at the
  // MortarConsumerInterface level
  params.addRelationshipManager("GhostHigherDLowerDPointNeighbors",
                                Moose::RelationshipManagerType::GEOMETRIC);

  params.addParam<VariableName>("secondary_variable", "Primal variable on secondary surface.");
  params.addParam<VariableName>(
      "primary_variable",
      "Primal variable on primary surface. If this parameter is not provided then the primary "
      "variable will be initialized to the secondary variable");
  params.makeParamNotRequired<NonlinearVariableName>("variable");
  params.setDocString(
      "variable",
      "The name of the lagrange multiplier variable that this constraint is applied to. This "
      "parameter may not be supplied in the case of using penalty methods for example");
  params.addParam<bool>(
      "compute_primal_residuals", true, "Whether to compute residuals for the primal variable.");
  params.addParam<bool>(
      "compute_lm_residuals", true, "Whether to compute Lagrange Multiplier residuals");
  params.addDeprecatedParam<MooseEnum>(
      "quadrature",
      MooseEnum("DEFAULT FIRST SECOND THIRD FOURTH", "DEFAULT"),
      "Polynomial basis order (think Variable order) to assume when building quadrature rules to "
      "use on mortar segments. "
      "For 2D mortar DEFAULT is recommended. "
      "For 3D mortar, QUAD meshes are integrated using triangular mortar segments. "
      "While DEFAULT order is typically sufficiently accurate, exact integration of "
      "QUAD mortar faces with first order polynomial bases (bilinears) requires building a "
      "quadrature rule based off of a *quadratic* (SECOND) polynomial basis on triangles. "
      "Similarly, exact integration of QUAD mortar faces with second order polynomial bases "
      "(biquadratics) requires building a quadrature rule based off of a *quartic* (FOURTH) "
      "polynomial basis on triangles. Note that the actual quadrature order will be double this "
      "parameter plus one.",
      "This parameter is deprecated in favor of "
      "'segment_quadrature' which directly specifies the quadrature order.");
  params.addParam<MooseEnum>(
      "segment_quadrature",
      MooseEnum("DEFAULT FIRST SECOND THIRD FOURTH FIFTH SIXTH SEVENTH EIGHTH NINTH", "DEFAULT"),
      "Mortar segment quadrature order. "
      "For 2D mortar DEFAULT is recommended. "
      "For 3D mortar, quad faces are integrated using triangular mortar segments. "
      "A finite element family of order p based on a quadrilateral element actually has polynomial "
      "order of 2*p because of the tensor-product nature of the element. Consequently, for exact "
      "integraton of something like a mass matrix term, if one is using a first order Lagrange "
      "variable (as an example), the 'segment_quadrature' should be set to 'fourth' because we "
      "double the polynomial order on the triangle to match the tensor product order on the quad, "
      "and then double again since we are multiplying the test and trial (shape) function "
      "polynomials for the mass matrix term.");
  params.addParam<bool>(
      "use_petrov_galerkin",
      false,
      "Whether to use the Petrov-Galerkin approach for the mortar-based constraints. If set to "
      "true, we use the standard basis as the test function and dual basis as "
      "the shape function for the interpolation of the Lagrange multiplier variable.");
  params.addCoupledVar("aux_lm",
                       "Auxiliary Lagrange multiplier variable that is utilized together with the "
                       "Petrov-Galerkin approach.");
  return params;
}

MortarConstraintBase::MortarConstraintBase(const InputParameters & parameters)
  : Constraint(parameters),
    NeighborCoupleableMooseVariableDependencyIntermediateInterface(this, false, false),
    MortarConsumerInterface(this),
    TwoMaterialPropertyInterface(this, Moose::EMPTY_BLOCK_IDS, getBoundaryIDs()),
    MooseVariableInterface<Real>(this,
                                 true,
                                 isParamValid("variable") ? "variable" : "secondary_variable",
                                 Moose::VarKindType::VAR_SOLVER,
                                 Moose::VarFieldType::VAR_FIELD_STANDARD),
    _fe_problem(*getCheckedPointerParam<FEProblemBase *>("_fe_problem_base")),
    _var(isParamValid("variable")
             ? &_subproblem.getStandardVariable(_tid, parameters.getMooseType("variable"))
             : nullptr),
    _secondary_var(
        isParamValid("secondary_variable")
            ? _sys.getActualFieldVariable<Real>(_tid, parameters.getMooseType("secondary_variable"))
            : _sys.getActualFieldVariable<Real>(_tid, parameters.getMooseType("primary_variable"))),
    _primary_var(
        isParamValid("primary_variable")
            ? _sys.getActualFieldVariable<Real>(_tid, parameters.getMooseType("primary_variable"))
            : _secondary_var),

    _compute_primal_residuals(getParam<bool>("compute_primal_residuals")),
    _compute_lm_residuals(!_var ? false : getParam<bool>("compute_lm_residuals")),
    _test_dummy(),
    _use_dual(_var ? _var->useDual() : false),
    _tangents(_assembly.tangents()),
    _coord(_assembly.mortarCoordTransformation()),
    _q_point(_assembly.qPointsMortar()),
    _use_petrov_galerkin(getParam<bool>("use_petrov_galerkin")),
    _aux_lm_var(isCoupled("aux_lm") ? getVar("aux_lm", 0) : nullptr),
    _test(_var
              ? ((_use_petrov_galerkin && _aux_lm_var) ? _aux_lm_var->phiLower() : _var->phiLower())
              : _test_dummy),
    _test_secondary(_secondary_var.phiFace()),
    _test_primary(_primary_var.phiFaceNeighbor()),
    _grad_test_secondary(_secondary_var.gradPhiFace()),
    _grad_test_primary(_primary_var.gradPhiFaceNeighbor()),
    _interior_secondary_elem(_assembly.elem()),
    _interior_primary_elem(_assembly.neighbor()),
    _displaced(getParam<bool>("use_displaced_mesh"))
{
  if (_use_dual)
    _assembly.activateDual();

  if (_use_petrov_galerkin && (!_use_dual))
    paramError("use_petrov_galerkin",
               "We need to set `use_dual = true` while using the Petrov-Galerkin approach");

  if (_use_petrov_galerkin && ((!isParamValid("aux_lm")) || _aux_lm_var == nullptr))
    paramError("use_petrov_galerkin",
               "We need to specify an auxiliary variable `aux_lm` while using the Petrov-Galerkin "
               "approach");

  if (_use_petrov_galerkin && _aux_lm_var->useDual())
    paramError("aux_lm",
               "Auxiliary LM variable needs to use standard shape function, i.e., set `use_dual = "
               "false`.");

  if (_use_petrov_galerkin)
    checkPetrovGalerkinQuadraticFaces(*this, *_var);

  if (isParamSetByUser("quadrature") && isParamSetByUser("segment_quadrature"))
    paramError("quadrature", "Only one of 'quadrature' and 'segment_quadrature' should be set.");

  // Note parameter is discretization order, we then convert to quadrature order
  const auto & p_order = getParam<MooseEnum>("quadrature");
  // If quadrature not DEFAULT, set mortar qrule
  if (p_order != "DEFAULT")
  {
    const Order q_order = static_cast<Order>(2 * Utility::string_to_enum<Order>(p_order) + 1);
    _assembly.setMortarQRule(q_order);
  }
  const auto & q_order_enum = getParam<MooseEnum>("segment_quadrature");
  if (q_order_enum != "DEFAULT")
  {
    const Order q_order = Utility::string_to_enum<Order>(q_order_enum);
    _assembly.setMortarQRule(q_order);
  }

  if (_var)
    addMooseVariableDependency(_var);
  addMooseVariableDependency(&_secondary_var);
  addMooseVariableDependency(&_primary_var);
}

void
MortarConstraintBase::computeResidual()
{
  precalculateResidual();

  if (_compute_primal_residuals)
  {
    // Compute the residual for the secondary interior primal dofs
    computeResidual(Moose::MortarType::Secondary);

    // Compute the residual for the primary interior primal dofs.
    computeResidual(Moose::MortarType::Primary);
  }

  if (_compute_lm_residuals)
    // Compute the residual for the lower dimensional LM dofs (if we even have an LM variable)
    computeResidual(Moose::MortarType::Lower);
}

void
MortarConstraintBase::computeJacobian()
{
  precalculateResidual();

  if (_compute_primal_residuals)
  {
    // Compute the jacobian for the secondary interior primal dofs
    computeJacobian(Moose::MortarType::Secondary);

    // Compute the jacobian for the primary interior primal dofs.
    if (!skipPrimaryJacobian())
      computeJacobian(Moose::MortarType::Primary);
  }

  if (_compute_lm_residuals)
    // Compute the jacobian for the lower dimensional LM dofs (if we even have an LM variable)
    computeJacobian(Moose::MortarType::Lower);
}

void
MortarConstraintBase::zeroInactiveLMDofs(const std::unordered_set<const Node *> & inactive_lm_nodes,
                                         const std::unordered_set<const Elem *> & inactive_lm_elems)
{
  // If no LM variable has been defined, skip
  if (!_var)
    return;

  const auto sn = _sys.number();
  const auto vn = _var->number();

  // If variable is nodal, zero DoFs based on inactive LM nodes
  if (_var->isNodal())
  {
    for (const auto node : inactive_lm_nodes)
    {
      // AutomaticMortarGeneration::computeInactiveLMNodes and
      // computeIncorrectEdgeDroppingInactiveLMNodes only return nodes owned by this processor.
      // The ownership check guarantees that no node is zeroed by more than one processor, which
      // would add its Jacobian/residual contribution once per processor and over-constrain the
      // dof.
      if (node->processor_id() != _subproblem.processor_id())
        continue;

      // Allow mixed Lagrange orders between primal and LM
      if (!node->n_comp(sn, vn))
        continue;

      const auto dof_index = node->dof_number(sn, vn, 0);
      // No scaling; this is not physics
      if (_assembly.computingJacobian())
        addJacobianElement(
            _assembly, /*element_value=*/1, dof_index, dof_index, /*scaling_factor=*/1);
      if (_assembly.computingResidual())
      {
        const Real lm_value = _var->getNodalValue(*node);
        addResiduals(_assembly,
                     std::array<Real, 1>{{lm_value}},
                     std::array<dof_id_type, 1>{{dof_index}},
                     /*scaling_factor=*/1);
      }
    }
  }
  // If variable is elemental, zero based on inactive LM elems
  else
  {
    for (const auto el : inactive_lm_elems)
    {
      const auto n_comp = el->n_comp(sn, vn);

      for (const auto comp : make_range(n_comp))
      {
        const auto dof_index = el->dof_number(sn, vn, comp);
        // No scaling; this is not physics
        if (_assembly.computingJacobian())
          addJacobianElement(
              _assembly, /*element_value=*/1, dof_index, dof_index, /*scaling_factor=*/1);
        if (_assembly.computingResidual())
        {
          const Real lm_value = _var->getElementalValue(el, comp);
          addResiduals(_assembly,
                       std::array<Real, 1>{{lm_value}},
                       std::array<dof_id_type, 1>{{dof_index}},
                       /*scaling_factor=*/1);
        }
      }
    }
  }
}

bool
MortarConstraintBase::skipPrimaryJacobian() const
{
  // Residual and Jacobian computed together would also skip the primary residual
  if (_fe_problem.currentlyComputingResidualAndJacobian())
    return false;

  if (!_skip_primary_jacobian)
  {
    bool skip = !_lower_primary_elem->interior_parent();
    if (skip)
    {
      const auto & nodal_bcs =
          _fe_problem.getNonlinearSystemBase(_sys.number()).getNodalBCWarehouse();
      bool prescribed = false;
      if (nodal_bcs.hasActiveBoundaryObjects(_primary_id))
        for (const auto & bc : nodal_bcs.getActiveBoundaryObjects(_primary_id))
          if (bc->variable().number() == _primary_var.number())
            prescribed = true;
      skip = prescribed;
    }
    _skip_primary_jacobian = skip;
  }
  return *_skip_primary_jacobian;
}
