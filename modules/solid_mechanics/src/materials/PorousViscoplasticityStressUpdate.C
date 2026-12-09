//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "PorousViscoplasticityStressUpdate.h"
#include "ElasticityTensorTools.h"
#include "libmesh/utility.h"
#include "MooseUtils.h"
#include "EigenADReal.h"

#include <Eigen/Dense>

namespace
{
template <typename T, std::size_t N>
using FixedMatrix = std::array<std::array<T, N>, N>;

template <typename T, std::size_t N>
using FixedVector = std::array<T, N>;

/**
 * Solve the small fixed-size linear systems used by the local constitutive update with partial
 * pivoting LU. A Real matrix is promoted when the right-hand side carries AD derivatives.
 *
 * Returns false for nonfinite input or output and for a numerically singular matrix.
 */
template <std::size_t N, typename MatrixValue, typename VectorValue>
bool
solveLinearSystem(const FixedMatrix<MatrixValue, N> & input,
                  const FixedVector<VectorValue, N> & rhs,
                  FixedVector<VectorValue, N> & solution)
{
  using std::abs;
  using Scalar = decltype(MatrixValue() * VectorValue());

  Eigen::Matrix<Scalar, N, N> matrix;
  Eigen::Matrix<Scalar, N, 1> vector;
  Real matrix_scale = 1.0;
  for (const auto row : make_range(N))
  {
    vector(row) = rhs[row];
    if (!std::isfinite(MetaPhysicL::raw_value(rhs[row])))
      return false;

    for (const auto column : make_range(N))
    {
      matrix(row, column) = input[row][column];
      const auto entry = MetaPhysicL::raw_value(input[row][column]);
      if (!std::isfinite(entry))
        return false;
      matrix_scale = std::max(matrix_scale, abs(entry));
    }
  }

  // Treat a pivot below 1e-14 times the largest entry (about 50 machine epsilons) as numerically
  // singular.
  const auto lu = matrix.partialPivLu();
  for (const auto i : make_range(N))
    if (!(abs(MetaPhysicL::raw_value(lu.matrixLU()(i, i))) > 1.0e-14 * matrix_scale))
      return false;

  const Eigen::Matrix<Scalar, N, 1> result = lu.solve(vector);
  for (const auto row : make_range(N))
  {
    solution[row] = result(row);
    if (!std::isfinite(MetaPhysicL::raw_value(solution[row])))
      return false;
  }

  return true;
}

/**
 * Return the mechanically scaled residual norm used only for convergence decisions.
 *
 * The p and q scales used by the Newton system contain elastic-modulus times
 * max_inelastic_increment terms for numerical conditioning. Those terms must not loosen the
 * physical convergence test, because max_inelastic_increment can be many orders of magnitude
 * larger than the actual constitutive increment.
 *
 * Scale the combined (Rp,Rq) stress residual by one physical driving-stress magnitude. The caller
 * supplies a reference that includes the trial matrix pressure, trial deviatoric stress, and the
 * model-specific hydrostatic pore/capillary drive. This is important when one mechanical component
 * is nearly zero:
 * pure shear should not require an Rp residual accurate to a tiny fraction of a pascal simply
 * because p_trial is zero, and a near-zero p_trial with a large pore pressure must still use that
 * hydrostatic drive in the acceptance scale.
 *
 * Comparing this norm to relative_tolerance is equivalent to the mixed criterion
 *
 *   ||R_mech|| <= absolute_stress_tolerance
 *                 + relative_tolerance * mechanical_reference_scale.
 *
 * The absolute term is deliberately independent of the selected relative tolerance. This keeps a
 * looser stagnation tolerance from also loosening the dimensional stress-residual floor.
 */
template <typename ResidualValue, std::size_t N>
Real
physicalMechanicalResidualMagnitude(const std::array<ResidualValue, N> & residual)
{
  static_assert(N >= 2, "The mechanical residual requires p and q components.");

  const auto residual_p = MetaPhysicL::raw_value(residual[0]);
  const auto residual_q = MetaPhysicL::raw_value(residual[1]);
  if (!std::isfinite(residual_p) || !std::isfinite(residual_q))
    return std::numeric_limits<Real>::infinity();

  return std::hypot(residual_p, residual_q);
}

Real
physicalMechanicalResidualLimit(const Real mechanical_reference_scale,
                                const Real absolute_stress_tolerance,
                                const Real relative_tolerance)
{
  using std::max;

  if (!(relative_tolerance > 0.0) || !std::isfinite(relative_tolerance) ||
      !std::isfinite(mechanical_reference_scale) || mechanical_reference_scale < 0.0)
    return std::numeric_limits<Real>::infinity();

  const auto bounded_absolute_stress_tolerance =
      max(absolute_stress_tolerance, std::numeric_limits<Real>::min());
  return bounded_absolute_stress_tolerance + relative_tolerance * mechanical_reference_scale;
}

template <typename ResidualValue, std::size_t N>
Real
physicalMechanicalResidualNorm(const std::array<ResidualValue, N> & residual,
                               const Real mechanical_reference_scale,
                               const Real absolute_stress_tolerance,
                               const Real relative_tolerance)
{
  const auto residual_magnitude = physicalMechanicalResidualMagnitude(residual);
  const auto residual_limit = physicalMechanicalResidualLimit(
      mechanical_reference_scale, absolute_stress_tolerance, relative_tolerance);

  if (!std::isfinite(residual_magnitude) || !std::isfinite(residual_limit) ||
      !(residual_limit > 0.0))
    return std::numeric_limits<Real>::infinity();

  // Return a norm compared directly with relative_tolerance while retaining the exact mixed
  // dimensional criterion documented above.
  return residual_magnitude / (residual_limit / relative_tolerance);
}

} // namespace

registerMooseObjectRenamed("SolidMechanicsApp",
                           ADViscoplasticityStressUpdate,
                           "09/30/2027 24:00",
                           ADPorousViscoplasticityStressUpdate);

registerMooseObject("SolidMechanicsApp", PorousViscoplasticityStressUpdate);
registerMooseObject("SolidMechanicsApp", ADPorousViscoplasticityStressUpdate);

template <bool is_ad, unsigned int N>
InputParameters
PorousViscoplasticityStressUpdateTempl<is_ad, N>::validParams()
{
  InputParameters params = ViscoplasticityStressUpdateBaseTempl<is_ad>::validParams();
  params += SingleVariableReturnMappingSolutionTempl<is_ad>::validParams();
  params.addClassDescription(
      "Computes the spherical LPS porous viscoplastic response by solving matrix hydrostatic "
      "stress, equivalent stress, and porosity simultaneously. One or more Norton creep laws may "
      "be supplied; each exponent is evaluated on its own exponent-dependent LPS gauge surface. "
      "Derived models may provide a porosity-dependent pressure closure.");
  params.addRequiredParam<std::vector<MaterialPropertyName>>(
      "coefficient",
      "One or more material property names for the nonnegative leading coefficients of Norton "
      "power laws. An exactly zero coefficient disables that mechanism without solving its gauge "
      "surface.");
  params.addRequiredRangeCheckedParam<std::vector<Real>>(
      "power",
      "power >= 1.0",
      "One or more stress exponents, each at least one, for the corresponding Norton power laws");
  params.addParam<MaterialPropertyName>(
      "additional_porosity_pressure",
      "Optional material property containing additional pressure in the porosity. Positive "
      "pressure adds to the tension-positive matrix hydrostatic stress. The pressure must use the "
      "same stress units as the constitutive model.");
  params.addRangeCheckedParam<Real>(
      "youngs_modulus_porosity_factor",
      0.0,
      "youngs_modulus_porosity_factor >= 0.0",
      "Linear total-porosity factor a_E in E(f) = E_dense * (1 - a_E * f). When nonzero, the "
      "elasticity tensor supplied to this stress update must be the non-porosity-corrected dense "
      "isotropic tensor; the correction is evaluated at the current local porosity inside the LPS "
      "solve.");
  params.setDocUnit("youngs_modulus_porosity_factor", "unitless");
  params.addRangeCheckedParam<Real>(
      "poissons_ratio_porosity_factor",
      0.0,
      "poissons_ratio_porosity_factor >= 0.0",
      "Linear total-porosity factor a_nu in nu(f) = nu_dense * (1 - a_nu * f). When nonzero, the "
      "elasticity tensor supplied to this stress update must be the non-porosity-corrected dense "
      "isotropic tensor; the correction is evaluated at the current local porosity inside the LPS "
      "solve.");
  params.setDocUnit("poissons_ratio_porosity_factor", "unitless");
  params.addRangeCheckedParam<Real>(
      "maximum_gauge_ratio",
      1.0e6,
      "maximum_gauge_ratio > 1.0",
      "Maximum ratio between the gauge stress and the equivalent stress/pressure scale. This "
      "must exceed one so the admissible gauge-root interval has positive width and should "
      "otherwise be a high number. It does not directly cap the converged value.");
  params.addParam<Real>("minimum_equivalent_stress",
                        1.0e-3,
                        "Minimum stress scale below which viscoplasticity is not calculated.");
  params.renameParam("minimum_equivalent_stress",
                     "minimum_stress_magnitude",
                     "Minimum value of equivalent or absolute value of the hydrostatic stress "
                     "below which viscoplasticity is not calculated.");
  params.addParam<Real>(
      "maximum_equivalent_stress",
      1.0e12,
      "Maximum value of equivalent or absolute value of the hydrostatic stress above which an "
      "exception is thrown instead of calculating the properties in this material.");
  params.renameParam(
      "maximum_equivalent_stress",
      "maximum_stress_magnitude",
      "Maximum value of equivalent or absolute value of the hydrostatic stress above which an "
      "exception is thrown instead of calculating the properties in this material.");
  MooseEnum substepping_type("NONE INCREMENT_BASED", "NONE");
  substepping_type.addDocumentation("NONE", "Do not use local constitutive substepping");
  substepping_type.addDocumentation(
      "INCREMENT_BASED",
      "Use local constitutive substeps controlled by the viscoplastic strain increment.");
  params.addParam<MooseEnum>(
      "use_substepping", substepping_type, "Whether and how to use local constitutive substepping");
  params.addRangeCheckedParam<Real>(
      "substep_strain_tolerance",
      0.1,
      "substep_strain_tolerance>0.0",
      "Target fraction of max_inelastic_increment allowed in one local substep. A value of 1 uses "
      "max_inelastic_increment itself as the local target. Fixed increment-based substepping sizes "
      "the step from the elastic-trial estimate; adaptive substepping initializes from the "
      "previous "
      "accepted substep-control rate and enforces this target using the admitted converged local "
      "increments.");
  params.addParam<bool>(
      "adaptive_substepping",
      false,
      "Initialize the substep count from the previous accepted global-step admitted inelastic "
      "rate, using one substep when that history is zero, and adaptively refine when the local "
      "solve "
      "fails or a converged local inelastic increment exceeds substep_strain_tolerance times "
      "max_inelastic_increment. The elastic-trial predictor is not used in adaptive mode.");
  params.addRangeCheckedParam<unsigned int>(
      "maximum_number_substeps",
      25,
      "maximum_number_substeps>=1",
      "Maximum number of local constitutive substeps before cutting the global timestep.");

  params.addRangeCheckedParam<Real>(
      "substep_tangent_perturbation",
      1.0e-8,
      "substep_tangent_perturbation>0.0",
      "Absolute symmetric-strain perturbation used to numerically differentiate the complete "
      "accepted non-AD constitutive path when more than one local substep is used. The accepted "
      "substep count is held fixed during the tangent replay so controller branch changes are not "
      "included in the material tangent. Centered differences are used when both perturbations "
      "succeed, with a one-sided fallback if one perturbation is inadmissible.");
  params.setDocUnit("substep_tangent_perturbation", "unitless");

  params.addParam<bool>(
      "use_propagated_substep_tangent",
      false,
      "Try analytical state-sensitivity propagation for smooth scalar non-AD multi-substep FULL "
      "tangents before falling back to complete-path numerical replay. The propagation currently "
      "covers constant isotropic elasticity, scalar porosity kinematics, and constitutive state "
      "owned by this generic material. Derived models that advance additional state must opt out "
      "until those state sensitivities are included.");

  params.addRangeCheckedParam<Real>("minimum_porosity",
                                    0.0,
                                    "minimum_porosity >= 0.0 & minimum_porosity < 1.0",
                                    "Lower bound for the coupled local porosity active set.");
  params.setDocUnit("minimum_porosity", "unitless");

  params.addRangeCheckedParam<Real>(
      "porosity_bound_tolerance",
      1.0e-12,
      "porosity_bound_tolerance > 0.0",
      "Absolute tolerance used to activate and release the local porosity lower bound.");

  params.addRangeCheckedParam<Real>(
      "local_newton_tolerance",
      1.0e-8,
      "local_newton_tolerance > 0.0",
      "Dimensionless convergence tolerance on the scaled coupled (p,q,f) residual norm.");

  params.addRangeCheckedParam<Real>(
      "local_newton_stagnation_tolerance",
      1.0e-7,
      "local_newton_stagnation_tolerance > 0.0",
      "Relative convergence tolerance used only for near-converged stalled or iteration-limited "
      "local solves. The dimensional stress-residual floor is not relaxed by this parameter.");

  params.addRangeCheckedParam<Real>(
      "local_newton_absolute_stress_tolerance",
      0.0,
      "local_newton_absolute_stress_tolerance >= 0.0",
      "Absolute Rp-Rq residual tolerance in Pa for local convergence. A value of zero uses "
      "minimum_stress_magnitude. Set a positive value "
      "to decouple convergence accuracy from the low-drive viscoplastic cutoff.");
  params.setDocUnit("local_newton_absolute_stress_tolerance", "Pa");

  params.addRangeCheckedParam<unsigned int>(
      "local_newton_max_iterations",
      30,
      "local_newton_max_iterations > 0",
      "Maximum coupled (p,q,f) Newton iterations in one local constitutive substep.");

  params.addRangeCheckedParam<Real>(
      "local_newton_relaxation",
      1.0,
      "local_newton_relaxation > 0.0 & local_newton_relaxation <= 1.0",
      "Initial damping applied to the coupled local Newton correction.");

  params.addRangeCheckedParam<unsigned int>(
      "local_newton_max_backtracks",
      12,
      "local_newton_max_backtracks > 0",
      "Maximum number of line-search halvings for one coupled local Newton correction.");

  params.addRangeCheckedParam<Real>(
      "local_porosity_scale_floor",
      1.0e-6,
      "local_porosity_scale_floor > 0.0",
      "Minimum physical scale used to certify convergence of the local porosity residual. The "
      "Newton variable and line-search merit use a separate characteristic porosity-change scale "
      "so conditioning can be improved without loosening the accepted constitutive tolerance.");

  params.addRangeCheckedParam<unsigned int>(
      "reduced_porosity_max_probes",
      20,
      "reduced_porosity_max_probes > 0",
      "Maximum fixed-porosity mechanical solves used while bracketing the reduced porosity root.");

  params.addRangeCheckedParam<Real>(
      "reduced_porosity_probe_growth",
      8.0,
      "reduced_porosity_probe_growth > 1.0",
      "Trust-region growth factor applied to distance from the porosity floor during reduced-root "
      "bracket discovery.");

  params.addRangeCheckedParam<unsigned int>(
      "reduced_porosity_root_max_iterations",
      64,
      "reduced_porosity_root_max_iterations > 0",
      "Maximum hybrid Newton/bisection iterations after a sign-changing reduced-porosity bracket "
      "has been found.");

  params.addParamNamesToGroup("youngs_modulus_porosity_factor poissons_ratio_porosity_factor",
                              "Porous Elasticity");

  params.addParamNamesToGroup(
      "verbose maximum_gauge_ratio maximum_stress_magnitude use_substepping "
      "substep_strain_tolerance adaptive_substepping maximum_number_substeps "
      "substep_tangent_perturbation use_propagated_substep_tangent minimum_porosity "
      "porosity_bound_tolerance local_newton_tolerance local_newton_stagnation_tolerance "
      "local_newton_absolute_stress_tolerance local_newton_max_iterations "
      "local_newton_relaxation local_newton_max_backtracks "
      "local_porosity_scale_floor reduced_porosity_max_probes reduced_porosity_probe_growth "
      "reduced_porosity_root_max_iterations",
      "Advanced");

  return params;
}

template <bool is_ad, unsigned int N>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::PorousViscoplasticityStressUpdateTempl(
    const InputParameters & parameters)
  : ViscoplasticityStressUpdateBaseTempl<is_ad>(parameters),
    SingleVariableReturnMappingSolutionTempl<is_ad>(parameters),
    _additional_porosity_pressure(this->isParamValid("additional_porosity_pressure")
                                      ? &this->template getGenericMaterialProperty<Real, is_ad>(
                                            "additional_porosity_pressure")
                                      : nullptr),
    _gauge_stress(
        this->template declareGenericProperty<Real, is_ad>(this->_base_name + "gauge_stress")),
    _maximum_gauge_ratio(this->template getParam<Real>("maximum_gauge_ratio")),
    _minimum_stress_magnitude(this->template getParam<Real>("minimum_stress_magnitude")),
    _maximum_stress_magnitude(this->template getParam<Real>("maximum_stress_magnitude")),
    _use_substepping(
        this->template getParam<MooseEnum>("use_substepping").template getEnum<SubsteppingType>()),
    _substep_tolerance(this->template getParam<Real>("substep_strain_tolerance")),
    _adaptive_substepping(this->template getParam<bool>("adaptive_substepping")),
    _maximum_number_substeps(this->template getParam<unsigned int>("maximum_number_substeps")),
    _substep_tangent_perturbation(this->template getParam<Real>("substep_tangent_perturbation")),
    _use_propagated_substep_tangent(
        this->template getParam<bool>("use_propagated_substep_tangent")),
    _effective_inelastic_strain_rate(this->template declareGenericProperty<Real, is_ad>(
        this->_base_name + "effective_" +
        this->template getParam<std::string>("inelastic_strain_name") + "_rate")),
    _effective_inelastic_strain_rate_old(this->template getMaterialPropertyOld<Real>(
        this->_base_name + "effective_" +
        this->template getParam<std::string>("inelastic_strain_name") + "_rate")),
    _substep_control_inelastic_strain_rate(this->template declareGenericProperty<Real, is_ad>(
        this->_base_name + "substep_control_effective_" +
        this->template getParam<std::string>("inelastic_strain_name") + "_rate")),
    _substep_control_inelastic_strain_rate_old(this->template getMaterialPropertyOld<Real>(
        this->_base_name + "substep_control_effective_" +
        this->template getParam<std::string>("inelastic_strain_name") + "_rate")),
    _suggested_number_substeps(0),
    _substep_control_inelastic_strain_increment(std::numeric_limits<Real>::quiet_NaN()),
    _hydro_stress(0.0),
    _identity_two(RankTwoTensor::initIdentity),
    _derivative(0.0),
    _compute_consistent_tangent(false),
    _compute_substep_sensitivity(false),
    _last_consistent_tangent(RankFourTensor::initIdentityFour),
    _youngs_modulus_porosity_factor(
        this->template getParam<Real>("youngs_modulus_porosity_factor")),
    _poissons_ratio_porosity_factor(
        this->template getParam<Real>("poissons_ratio_porosity_factor")),
    _minimum_porosity(this->template getParam<Real>("minimum_porosity")),
    _porosity_bound_tolerance(this->template getParam<Real>("porosity_bound_tolerance")),
    _local_newton_tolerance(this->template getParam<Real>("local_newton_tolerance")),
    _local_newton_stagnation_tolerance(
        this->template getParam<Real>("local_newton_stagnation_tolerance")),
    _local_newton_absolute_stress_tolerance(
        this->template getParam<Real>("local_newton_absolute_stress_tolerance") > 0.0
            ? this->template getParam<Real>("local_newton_absolute_stress_tolerance")
            : _minimum_stress_magnitude),
    _local_newton_max_iterations(
        this->template getParam<unsigned int>("local_newton_max_iterations")),
    _local_newton_relaxation(this->template getParam<Real>("local_newton_relaxation")),
    _local_newton_max_backtracks(
        this->template getParam<unsigned int>("local_newton_max_backtracks")),
    _local_porosity_scale_floor(this->template getParam<Real>("local_porosity_scale_floor")),
    _reduced_porosity_max_probes(
        this->template getParam<unsigned int>("reduced_porosity_max_probes")),
    _reduced_porosity_probe_growth(this->template getParam<Real>("reduced_porosity_probe_growth")),
    _reduced_porosity_root_max_iterations(
        this->template getParam<unsigned int>("reduced_porosity_root_max_iterations"))
{
  this->_check_range = true;

  const auto & coefficient_names =
      this->template getParam<std::vector<MaterialPropertyName>>("coefficient");
  const auto & powers = this->template getParam<std::vector<Real>>("power");

  if (coefficient_names.empty())
    this->paramError("coefficient", "At least one creep coefficient must be supplied.");
  if (powers.empty())
    this->paramError("power", "At least one creep exponent must be supplied.");
  if (coefficient_names.size() != powers.size())
    this->paramError("power",
                     "The number of power entries must equal the number of coefficient entries.");

  _creep_laws.reserve(powers.size());
  for (auto i = std::size_t{0}; i < powers.size(); ++i)
  {
    const auto power_factor = (powers[i] - 1.0) / (powers[i] + 1.0);

    const auto * coefficient =
        &this->template getGenericMaterialProperty<Real, is_ad>(coefficient_names[i]);

    _creep_laws.push_back({coefficient, powers[i], power_factor});
  }

  if (_creep_laws.size() > 1)
  {
    _gauge_stress_laws.reserve(_creep_laws.size());
    for (auto i = std::size_t{0}; i < _creep_laws.size(); ++i)
      _gauge_stress_laws.push_back(&this->template declareGenericProperty<Real, is_ad>(
          this->_base_name + "gauge_stress_" + std::to_string(i)));
  }

  if (parameters.isParamSetByUser("maximum_number_substeps") &&
      _use_substepping == SubsteppingType::NONE)
    this->paramError("maximum_number_substeps",
                     "maximum_number_substeps can only be used when use_substepping is enabled.");

  if (_adaptive_substepping && _use_substepping == SubsteppingType::NONE)
    this->paramError("adaptive_substepping",
                     "adaptive_substepping can only be used when use_substepping is enabled.");

  if (_use_substepping != SubsteppingType::NONE && this->_max_inelastic_increment <= 0.0)
    this->paramError("max_inelastic_increment",
                     "max_inelastic_increment must be positive when substepping is enabled.");

  if (!std::isfinite(_maximum_gauge_ratio))
    this->paramError("maximum_gauge_ratio", "maximum_gauge_ratio must be finite.");

  if (!std::isfinite(_minimum_stress_magnitude) || _minimum_stress_magnitude < 0.0)
    this->paramError("minimum_stress_magnitude",
                     "minimum_stress_magnitude must be finite and nonnegative.");

  if (!(_maximum_stress_magnitude > _minimum_stress_magnitude))
    this->paramError("maximum_stress_magnitude",
                     "maximum_stress_magnitude must be greater than "
                     "minimum_stress_magnitude.");

  if (_local_newton_stagnation_tolerance < _local_newton_tolerance)
    this->paramError("local_newton_stagnation_tolerance",
                     "local_newton_stagnation_tolerance must be greater than or equal to "
                     "local_newton_tolerance.");
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::creepCoefficient(
    const std::size_t law_index) const
{
  mooseAssert(law_index < _creep_laws.size(), "Creep-law index is out of range.");

  const auto coefficient = (*_creep_laws[law_index].coefficient)[_qp];
  const auto coefficient_raw = MetaPhysicL::raw_value(coefficient);
  if (!std::isfinite(coefficient_raw) || coefficient_raw < 0.0)
    mooseException("In ",
                   _name,
                   ": Norton coefficient for creep law ",
                   law_index,
                   " must be finite and nonnegative. coefficient = ",
                   coefficient_raw,
                   ".");

  return coefficient;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeCreepRate(
    const CreepLaw & law,
    const GenericReal<is_ad> & coefficient,
    const GenericReal<is_ad> & gauge_stress)
{
  if (law.power == 1.0)
    return coefficient * gauge_stress;
  if (law.power == 3.0)
    return coefficient * gauge_stress * gauge_stress * gauge_stress;

  using std::pow;
  return coefficient * pow(gauge_stress, law.power);
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::setGaugeStress(
    const std::size_t law_index, const GenericReal<is_ad> & gauge_stress)
{
  mooseAssert(law_index < _creep_laws.size(), "Creep-law index is out of range.");

  if (!_gauge_stress_laws.empty())
    (*_gauge_stress_laws[law_index])[_qp] = gauge_stress;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::setGaugeStresses(
    const GenericReal<is_ad> & equiv_stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & porosity)
{
  const auto has_drive = hasViscoplasticDrive(equiv_stress, hydrostatic_stress, porosity);
  auto primary_set = false;
  _gauge_stress[_qp] = 0.0;

  for (auto law_index = std::size_t{0}; law_index < _creep_laws.size(); ++law_index)
  {
    const auto coefficient = creepCoefficient(law_index);
    const auto zero_coefficient = MetaPhysicL::raw_value(coefficient) == 0.0;
    // A single law still reports its gauge stress when C = 0. In a multi-law model, an
    // exactly zero coefficient denotes an inactive mechanism and its per-law gauge remains zero.
    if (zero_coefficient && _creep_laws.size() > 1)
    {
      setGaugeStress(law_index, GenericReal<is_ad>(0.0));
      continue;
    }

    auto gauge_stress = equiv_stress;
    if (has_drive)
      gauge_stress =
          computeGaugeStress(equiv_stress, hydrostatic_stress, porosity, _creep_laws[law_index]);
    setGaugeStress(law_index, gauge_stress);
    if (!primary_set)
    {
      _gauge_stress[_qp] = gauge_stress;
      primary_set = true;
    }
  }
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::initQpStatefulProperties()
{
  ViscoplasticityStressUpdateBaseTempl<is_ad>::initQpStatefulProperties();
  _effective_inelastic_strain_rate[_qp] = 0.0;
  _substep_control_inelastic_strain_rate[_qp] = 0.0;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::propagateQpStatefulProperties()
{
  ViscoplasticityStressUpdateBaseTempl<is_ad>::propagateQpStatefulProperties();
  _effective_inelastic_strain_rate[_qp] = _effective_inelastic_strain_rate_old[_qp];
  _substep_control_inelastic_strain_rate[_qp] = _substep_control_inelastic_strain_rate_old[_qp];
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::resetIncrementalMaterialProperties()
{
  _effective_inelastic_strain[_qp] = _effective_inelastic_strain_old[_qp];
  _inelastic_strain[_qp] = _inelastic_strain_old[_qp];
  _effective_inelastic_strain_rate[_qp] = _effective_inelastic_strain_rate_old[_qp];
  _substep_control_inelastic_strain_rate[_qp] = _substep_control_inelastic_strain_rate_old[_qp];
  _substep_control_inelastic_strain_increment = std::numeric_limits<Real>::quiet_NaN();
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::matrixHydroStress(
    const GenericRankTwoTensor<is_ad> & stress) const
{
  return stress.trace() / 3.0;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::effectiveHydroStress(
    const GenericReal<is_ad> & matrix_hydro_stress) const
{
  auto effective_hydro_stress = matrix_hydro_stress;
  if (_additional_porosity_pressure)
    effective_hydro_stress += (*_additional_porosity_pressure)[_qp];

  return effective_hydro_stress;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::HydrostaticStressState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluateHydrostaticStress(
    const GenericReal<is_ad> & matrix_hydro_stress, const GenericReal<is_ad> & /*porosity*/) const
{
  return HydrostaticStressState::onePopulation(effectiveHydroStress(matrix_hydro_stress), 0.0);
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::HydrostaticStressState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::HydrostaticStressState::onePopulation(
    const GenericReal<is_ad> & effective_hydro_stress,
    const GenericReal<is_ad> & deffective_hydro_df)
{
  auto state = HydrostaticStressState{};
  state.populations[0].effective_hydro_stress = effective_hydro_stress;
  state.populations[0].deffective_hydro_dporosity[0] = deffective_hydro_df;
  return state;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::PorePorosityState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::porePorosityState(
    const GenericReal<is_ad> & total_porosity) const
{
  auto state = PorePorosityState{};
  state[0] = total_porosity;
  return state;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::porePorosityFloor(
    const unsigned int population_index, const PorePorosityState & pore_porosity_begin) const
{
  if (population_index >= N)
    mooseException("In ", this->_name, ": invalid pore-population floor index.");

  const auto total_begin = populationSum(pore_porosity_begin);
  if (total_begin <= 0.0)
    mooseException("In ", this->_name, ": pore-population floor requires positive porosity.");

  return _minimum_porosity * pore_porosity_begin[population_index] / total_begin;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::HydrostaticStressState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluatePorePopulationHydrostaticStress(
    const GenericReal<is_ad> & matrix_hydro_stress, const PorePorosityState & pore_porosity) const
{
  const auto total_porosity = populationSum(pore_porosity);
  const auto one_population =
      evaluateHydrostaticStress(matrix_hydro_stress, total_porosity).populations[0];
  auto state = HydrostaticStressState{};
  state.population_count = N;
  for (const auto population_index : make_range(N))
  {
    auto & population = state.populations[population_index];
    population = one_population;
    population.fraction = pore_porosity[population_index] / total_porosity;
    // Each population porosity changes total porosity one-for-one.
    population.deffective_hydro_dporosity.fill(one_population.deffective_hydro_dporosity[0]);
  }
  return state;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::porePorosityStateAccepted(
    const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    const PorePorosityState & pore_porosity)
{
  porosityStateAccepted(inelastic_strain_increment, populationSum(pore_porosity));
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::HydrostaticStressState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::localHydrostaticStress(
    const GenericReal<is_ad> & matrix_hydro_stress, const PopulationState<M> & pore_porosity) const
{
  auto state = HydrostaticStressState{};
  if constexpr (M == 1)
    state = evaluateHydrostaticStress(matrix_hydro_stress, pore_porosity[0]);
  else
  {
    static_assert(M == N, "A local solve advances either one or all pore populations.");
    state = evaluatePorePopulationHydrostaticStress(matrix_hydro_stress, pore_porosity);
  }

  if (state.population_count != M)
    mooseException("In ",
                   this->_name,
                   ": the local solve requires one hydrostatic population per pore population.");
  return state;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::localPorosityStateAccepted(
    const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    const PopulationState<M> & pore_porosity)
{
  if constexpr (M == 1)
    porosityStateAccepted(inelastic_strain_increment, pore_porosity[0]);
  else
    porePorosityStateAccepted(inelastic_strain_increment, pore_porosity);
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::validateHydrostaticStressState(
    const HydrostaticStressState & state, const char * stage) const
{
  const auto population_count = state.population_count;
  if (population_count > N)
    mooseException("In ",
                   _name,
                   ": invalid number of hydrostatic-stress populations during ",
                   stage,
                   ". population_count = ",
                   population_count,
                   ".");

  auto fraction_sum = Real(0.0);
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = state.populations[population_index];
    const auto fraction = MetaPhysicL::raw_value(population.fraction);
    const auto effective_hydro_stress = MetaPhysicL::raw_value(population.effective_hydro_stress);

    if (!std::isfinite(fraction) || fraction < 0.0 || fraction > 1.0 ||
        !std::isfinite(effective_hydro_stress))
      mooseException("In ",
                     _name,
                     ": invalid hydrostatic-stress population during ",
                     stage,
                     " at population ",
                     population_index,
                     ". fraction = ",
                     fraction,
                     ", effective_hydro_stress = ",
                     effective_hydro_stress,
                     ".");

    for (const auto & derivative : population.deffective_hydro_dporosity)
      if (!std::isfinite(MetaPhysicL::raw_value(derivative)))
        mooseException("In ",
                       _name,
                       ": nonfinite pore-pressure derivative during ",
                       stage,
                       " at population ",
                       population_index,
                       ".");

    fraction_sum += fraction;
  }

  if (std::abs(fraction_sum - 1.0) > 1.0e-12)
    mooseException("In ",
                   _name,
                   ": hydrostatic-stress population fractions must sum to one during ",
                   stage,
                   ". fraction sum = ",
                   fraction_sum,
                   ".");
}

template <bool is_ad, unsigned int N>
TangentCalculationMethod
PorousViscoplasticityStressUpdateTempl<is_ad, N>::getTangentCalculationMethod()
{
  if constexpr (is_ad)
  {
    mooseError("getTangentCalculationMethod called: no tangent moduli calculation is needed "
               "while using AD");
    return TangentCalculationMethod::ELASTIC;
  }
  else
  {
    // The one-step tangent is analytical. Multi-substep integration numerically differentiates the
    // complete accepted fixed-substep constitutive map, including derived-model state evolution.
    return TangentCalculationMethod::FULL;
  }
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeTimeStepLimit()
{
  const auto admitted_rate =
      std::abs(MetaPhysicL::raw_value(_substep_control_inelastic_strain_rate[_qp]));
  if (!std::isfinite(admitted_rate))
    mooseException("In ", _name, ": admitted inelastic strain rate is nonfinite.");

  if (admitted_rate == 0.0)
    return std::numeric_limits<Real>::max();

  /*
   * The local floor active set can reject volumetric creep that remains present in the physical
   * equivalent-creep diagnostic. Use the admitted controller rate here so the material timestep
   * recommendation is consistent with the adaptive local controller. Mixed/deviatoric motion
   * remains represented by substepControlIncrement().
   */
  return this->_max_inelastic_increment / admitted_rate;
}

template <bool is_ad, unsigned int N>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::hasViscoplasticDrive(
    const GenericReal<is_ad> & equiv_stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & porosity) const
{
  using std::abs;

  if (equiv_stress > _minimum_stress_magnitude)
    return true;

  if (porosity <= 0.0)
    return false;

  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    if (population.fraction > 0.0 &&
        abs(population.effective_hydro_stress) > _minimum_stress_magnitude)
      return true;
  }

  return false;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::gaugeStressScale(
    const GenericReal<is_ad> & equiv_stress,
    const HydrostaticStressState & hydrostatic_stress) const
{
  using std::abs;

  auto scale = equiv_stress;
  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    if (population.fraction <= 0.0)
      continue;

    const auto hydro_scale = abs(population.effective_hydro_stress);
    if (hydro_scale > scale)
      scale = hydro_scale;
  }

  if (scale < _minimum_stress_magnitude)
    scale = _minimum_stress_magnitude;

  return scale;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::equivalentStress(
    const GenericRankTwoTensor<is_ad> & dev_stress)
{
  using std::sqrt;

  const auto squared = dev_stress.doubleContraction(dev_stress);
  return squared == 0.0 ? GenericReal<is_ad>(0.0) : sqrt(1.5 * squared);
}

template <bool is_ad, unsigned int N>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::porosityDependentElasticityEnabled() const
{
  return _youngs_modulus_porosity_factor != 0.0 || _poissons_ratio_porosity_factor != 0.0;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::PorosityElasticityState
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluatePorosityElasticity(
    const GenericRankFourTensor<is_ad> & dense_elasticity_tensor,
    const GenericReal<is_ad> & porosity) const
{
  auto state = PorosityElasticityState{};
  state.dporosity.zero();

  if (!porosityDependentElasticityEnabled())
  {
    state.tensor = dense_elasticity_tensor;
    return state;
  }

  const auto porosity_raw = MetaPhysicL::raw_value(porosity);
  if (!std::isfinite(porosity_raw) || porosity_raw < 0.0 || porosity_raw >= 1.0)
    mooseException("In ",
                   this->_name,
                   ": porosity-dependent elasticity requires total porosity in [0, 1). f = ",
                   porosity_raw,
                   ".");

  /*
   * The porous LPS response is isotropic. Recover dense isotropic K and G from the caller-supplied
   * tensor, convert them to E and nu, apply the user-supplied linear porosity correlations, then
   * rebuild the isotropic tensor at the current local porosity. Keeping this operation inside the
   * p-q-f solve lets elastic stiffening during pore collapse and softening during pore growth act
   * immediately rather than one global timestep later.
   */
  const auto dense_bulk = ElasticityTensorTools::getIsotropicBulkModulus(dense_elasticity_tensor);
  const auto dense_shear = ElasticityTensorTools::getIsotropicShearModulus(dense_elasticity_tensor);

  if (MetaPhysicL::raw_value(dense_bulk) <= 0.0 || MetaPhysicL::raw_value(dense_shear) <= 0.0)
    mooseException("In ",
                   this->_name,
                   ": porosity-dependent elasticity requires a positive-definite dense isotropic "
                   "elasticity tensor.");

  const auto dense_youngs =
      ElasticityTensorTools::getIsotropicYoungsModulus(dense_elasticity_tensor);
  const auto dense_poissons =
      ElasticityTensorTools::getIsotropicPoissonsRatio(dense_elasticity_tensor);

  const auto youngs_factor = 1.0 - _youngs_modulus_porosity_factor * porosity;
  const auto poissons_factor = 1.0 - _poissons_ratio_porosity_factor * porosity;
  const auto youngs = dense_youngs * youngs_factor;
  const auto poissons = dense_poissons * poissons_factor;
  const auto dyoungs_df = -_youngs_modulus_porosity_factor * dense_youngs;
  const auto dpoissons_df = -_poissons_ratio_porosity_factor * dense_poissons;

  const auto one_minus_two_nu = 1.0 - 2.0 * poissons;
  const auto one_plus_nu = 1.0 + poissons;
  if (MetaPhysicL::raw_value(youngs_factor) <= 0.0 ||
      MetaPhysicL::raw_value(one_minus_two_nu) <= 0.0 || MetaPhysicL::raw_value(one_plus_nu) <= 0.0)
    mooseException("In ",
                   this->_name,
                   ": porosity-dependent elasticity produced an inadmissible isotropic state at f "
                   "= ",
                   porosity_raw,
                   ". E/E_dense = ",
                   MetaPhysicL::raw_value(youngs_factor),
                   ", nu = ",
                   MetaPhysicL::raw_value(poissons),
                   ".");

  const auto bulk = youngs / (3.0 * one_minus_two_nu);
  const auto shear = youngs / (2.0 * one_plus_nu);
  const auto dbulk_df = dyoungs_df / (3.0 * one_minus_two_nu) +
                        2.0 * youngs * dpoissons_df / (3.0 * Utility::pow<2>(one_minus_two_nu));
  const auto dshear_df = dyoungs_df / (2.0 * one_plus_nu) -
                         youngs * dpoissons_df / (2.0 * Utility::pow<2>(one_plus_nu));
  const auto lambda = bulk - 2.0 * shear / 3.0;
  const auto dlambda_df = dbulk_df - 2.0 * dshear_df / 3.0;

  state.tensor.fillSymmetricIsotropic(lambda, shear);
  // The isotropic tensor is linear in (lambda, G), so its porosity derivative has the same form.
  state.dporosity.fillSymmetricIsotropic(dlambda_df, dshear_df);

  return state;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::ConstitutiveStateSnapshot
PorousViscoplasticityStressUpdateTempl<is_ad, N>::captureConstitutiveState(
    const GenericRankTwoTensor<is_ad> & strain_increment,
    const GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    const GenericRankTwoTensor<is_ad> & stress) const
{
  auto snapshot = ConstitutiveStateSnapshot{};
  snapshot.strain_increment = strain_increment;
  snapshot.inelastic_strain_increment = inelastic_strain_increment;
  snapshot.stress = stress;
  snapshot.intermediate_porosity = _intermediate_porosity;
  snapshot.hydro_stress = _hydro_stress;
  snapshot.gauge_stress = _gauge_stress[_qp];
  snapshot.gauge_stresses.reserve(_gauge_stress_laws.size());
  for (const auto * gauge_stress : _gauge_stress_laws)
    snapshot.gauge_stresses.push_back((*gauge_stress)[_qp]);

  return snapshot;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::restoreConstitutiveState(
    const ConstitutiveStateSnapshot & snapshot,
    GenericRankTwoTensor<is_ad> & strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress)
{
  mooseAssert(snapshot.gauge_stresses.size() == _gauge_stress_laws.size(),
              "Gauge-stress snapshot size must match the configured creep laws.");

  this->resetConstitutiveTimeStep();
  strain_increment = snapshot.strain_increment;
  inelastic_strain_increment = snapshot.inelastic_strain_increment;
  stress = snapshot.stress;
  resetIncrementalMaterialProperties();
  _intermediate_porosity = snapshot.intermediate_porosity;
  _hydro_stress = snapshot.hydro_stress;
  _gauge_stress[_qp] = snapshot.gauge_stress;
  for (auto law_index = std::size_t{0}; law_index < _gauge_stress_laws.size(); ++law_index)
    (*_gauge_stress_laws[law_index])[_qp] = snapshot.gauge_stresses[law_index];
}

template <bool is_ad, unsigned int N>
std::optional<RankFourTensor>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computePropagatedSubsteppedConsistentTangent(
    const ConstitutiveStateSnapshot & snapshot,
    const GenericReal<is_ad> & beginning_porosity,
    GenericRankTwoTensor<is_ad> & strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress_new,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const RankTwoTensor & elastic_strain_old,
    const unsigned int total_number_substeps)
{
  if constexpr (is_ad)
    return std::nullopt;
  else
  {

    /*
     * The first propagation tranche is deliberately narrow. With constant isotropic elasticity,
     * the local mechanical map depends on elastic_strain_old and the current substep increment only
     * through their sum, so the existing one-step analytical tangent supplies both partial
     * derivatives. Porosity contributes one additional scalar history sensitivity. Multiple
     * pore populations, porosity-dependent elasticity, active porosity bounds, and derived-model
     * state retain the complete-path numerical tangent until their history sensitivities are
     * explicitly represented.
     */
    if (!supportsGenericSubstepTangentPropagation() || porosityDependentElasticityEnabled())
      return std::nullopt;

    mooseAssert(total_number_substeps > 1,
                "Propagated substep tangents are only needed for multiple local substeps.");

    restoreConstitutiveState(snapshot, strain_increment, inelastic_strain_increment, stress_new);
    _intermediate_porosity = beginning_porosity;
    _suggested_number_substeps = 0;
    strain_increment = snapshot.strain_increment;
    inelastic_strain_increment.zero();
    stress_new = snapshot.stress;

    const auto previous_tangent_request = _compute_consistent_tangent;
    const auto previous_sensitivity_request = _compute_substep_sensitivity;
    _compute_consistent_tangent = true;
    _compute_substep_sensitivity = true;

    auto tangent = RankFourTensor{};
    tangent.zero();
    auto tangent_valid = true;

    try
    {
      updateStateSubstepInternal(strain_increment,
                                 inelastic_strain_increment,
                                 stress_new,
                                 elasticity_tensor,
                                 elastic_strain_old,
                                 total_number_substeps,
                                 false,
                                 &tangent,
                                 &tangent_valid);
    }
    catch (const MooseException &)
    {
      tangent_valid = false;
    }

    _compute_consistent_tangent = previous_tangent_request;
    _compute_substep_sensitivity = previous_sensitivity_request;

    if (!tangent_valid)
      return std::nullopt;

    for (auto i = 0u; i < 3; ++i)
      for (auto j = 0u; j < 3; ++j)
        for (auto k = 0u; k < 3; ++k)
          for (auto l = 0u; l < 3; ++l)
            if (!std::isfinite(tangent(i, j, k, l)))
              return std::nullopt;

    return tangent;
  }
}

template <bool is_ad, unsigned int N>
RankFourTensor
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeSubsteppedConsistentTangent(
    const ConstitutiveStateSnapshot & snapshot,
    const GenericReal<is_ad> & beginning_porosity,
    const RankTwoTensor & accepted_stress,
    GenericRankTwoTensor<is_ad> & strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress_new,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const RankTwoTensor & elastic_strain_old,
    const unsigned int total_number_substeps)
{
  if constexpr (is_ad)
  {
    mooseError("computeSubsteppedConsistentTangent is only used by the non-AD stress update.");
    return RankFourTensor(RankFourTensor::initIdentityFour);
  }
  else
  {
    mooseAssert(total_number_substeps > 1,
                "The numerical substep tangent is only needed for multiple local substeps.");

    /*
     * Differentiate the complete accepted constitutive map rather than the final local substep.
     * Holding the accepted substep count fixed is intentional: the material tangent is the local
     * derivative of the accepted constitutive branch, not a derivative of the discrete controller
     * decision that selected N. Each replay starts from the beginning-of-global-step material
     * state, so derived classes naturally replay gas inventory, pore topology, and other substep
     * state. Successful perturbations remain eligible even if their active-set/topology history
     * differs from the accepted path, so the tangent is then a secant across the branch change.
     */
    constexpr std::array<std::array<unsigned int, 2>, 6> symmetric_components = {
        {{{0, 0}}, {{1, 1}}, {{2, 2}}, {{0, 1}}, {{0, 2}}, {{1, 2}}}};

    auto tangent = RankFourTensor{};
    tangent.zero();

    const auto replay = [&](const unsigned int k,
                            const unsigned int l,
                            const Real signed_perturbation) -> std::optional<RankTwoTensor>
    {
      auto replay_strain_increment = snapshot.strain_increment;
      auto replay_inelastic_strain_increment = snapshot.inelastic_strain_increment;
      auto replay_stress = snapshot.stress;

      restoreConstitutiveState(
          snapshot, replay_strain_increment, replay_inelastic_strain_increment, replay_stress);
      _intermediate_porosity = beginning_porosity;
      _suggested_number_substeps = 0;
      replay_inelastic_strain_increment.zero();

      replay_strain_increment(k, l) += signed_perturbation;
      if (k != l)
        replay_strain_increment(l, k) += signed_perturbation;

      try
      {
        updateStateSubstepInternal(replay_strain_increment,
                                   replay_inelastic_strain_increment,
                                   replay_stress,
                                   elasticity_tensor,
                                   elastic_strain_old,
                                   total_number_substeps,
                                   false);
      }
      catch (const MooseException &)
      {
        // A nearby perturbation may become inadmissible. Restore immediately and let the caller
        // use the successful side as a one-sided derivative when possible.
        restoreConstitutiveState(
            snapshot, replay_strain_increment, replay_inelastic_strain_increment, replay_stress);
        return std::nullopt;
      }

      return RankTwoTensor(replay_stress);
    };

    const auto h = _substep_tangent_perturbation;
    for (const auto & component : symmetric_components)
    {
      const auto k = component[0];
      const auto l = component[1];
      const auto stress_plus = replay(k, l, h);
      const auto stress_minus = replay(k, l, -h);

      auto directional_derivative = RankTwoTensor{};
      if (stress_plus && stress_minus)
        directional_derivative = (*stress_plus - *stress_minus) / (2.0 * h);
      else if (stress_plus)
        directional_derivative = (*stress_plus - accepted_stress) / h;
      else if (stress_minus)
        directional_derivative = (accepted_stress - *stress_minus) / h;
      else
      {
        restoreConstitutiveState(
            snapshot, strain_increment, inelastic_strain_increment, stress_new);
        mooseException("In ",
                       _name,
                       ": both strain perturbations failed while constructing the full "
                       "multi-substep tangent for component (",
                       k,
                       ", ",
                       l,
                       "). Reduce substep_tangent_perturbation or cut the global timestep.");
      }

      // A symmetric shear perturbation changes both epsilon_kl and epsilon_lk by h. Rank-four
      // contraction contains both minor-symmetric terms, so each tensor component receives half
      // of that directional derivative for k != l.
      const auto input_component_factor = k == l ? 1.0 : 0.5;
      for (auto i = 0u; i < 3; ++i)
        for (auto j = 0u; j < 3; ++j)
        {
          const auto symmetric_stress_derivative =
              0.5 * (directional_derivative(i, j) + directional_derivative(j, i));
          const auto value = input_component_factor * symmetric_stress_derivative;
          if (!std::isfinite(value))
          {
            restoreConstitutiveState(
                snapshot, strain_increment, inelastic_strain_increment, stress_new);
            mooseException("In ",
                           _name,
                           ": nonfinite full multi-substep tangent component (",
                           i,
                           ", ",
                           j,
                           ", ",
                           k,
                           ", ",
                           l,
                           ").");
          }
          tangent(i, j, k, l) = value;
          tangent(i, j, l, k) = value;
        }
    }

    /*
     * Replays mutate stateful material properties. Restore the beginning state and execute the
     * unperturbed accepted path once more so the caller receives exactly the same accepted state it
     * had before tangent construction, including all derived-model substep state.
     */
    restoreConstitutiveState(snapshot, strain_increment, inelastic_strain_increment, stress_new);
    _intermediate_porosity = beginning_porosity;
    _suggested_number_substeps = 0;
    strain_increment = snapshot.strain_increment;
    inelastic_strain_increment.zero();
    stress_new = snapshot.stress;
    updateStateSubstepInternal(strain_increment,
                               inelastic_strain_increment,
                               stress_new,
                               elasticity_tensor,
                               elastic_strain_old,
                               total_number_substeps,
                               false);

    return tangent;
  }
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::updateState(
    GenericRankTwoTensor<is_ad> & elastic_strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    const GenericRankTwoTensor<is_ad> & /*rotation_increment*/,
    GenericRankTwoTensor<is_ad> & stress,
    const RankTwoTensor & /*stress_old*/,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const RankTwoTensor & elastic_strain_old,
    const bool compute_full_tangent_operator,
    RankFourTensor & tangent_operator)
{
  const auto tangent_requested = !is_ad && compute_full_tangent_operator;
  _compute_consistent_tangent = tangent_requested;
  _compute_substep_sensitivity = false;

  // _dt aliases FEProblem::dt(), so never use it as constitutive scratch storage.
  this->resetConstitutiveTimeStep();
  this->updateIntermediatePorosity(elastic_strain_increment);
  resetIncrementalMaterialProperties();
  updateStateSubstepInternal(elastic_strain_increment,
                             inelastic_strain_increment,
                             stress,
                             elasticity_tensor,
                             elastic_strain_old,
                             1,
                             true);

  if constexpr (!is_ad)
    if (tangent_requested)
      tangent_operator = _last_consistent_tangent;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::boundedBeginningPorosity() const
{
  auto porosity_begin = this->_intermediate_porosity;
  const auto porosity_floor = scalarPorosityFloor();
  const auto raw_porosity_begin = MetaPhysicL::raw_value(porosity_begin);
  const auto raw_porosity_floor = MetaPhysicL::raw_value(porosity_floor);
  if (!std::isfinite(raw_porosity_begin))
    mooseException("In ",
                   this->_name,
                   ": nonfinite beginning-of-substep porosity at qp ",
                   this->_qp,
                   ". porosity = ",
                   raw_porosity_begin,
                   ".");
  if (!std::isfinite(raw_porosity_floor) || raw_porosity_floor < 0.0 || raw_porosity_floor >= 1.0)
    mooseException("In ",
                   this->_name,
                   ": invalid scalar porosity floor at qp ",
                   this->_qp,
                   ". floor = ",
                   raw_porosity_floor,
                   ".");

  if (porosity_begin < porosity_floor)
  {
    if (porosity_floor - porosity_begin > _porosity_bound_tolerance)
      mooseException("In ",
                     this->_name,
                     ": beginning-of-substep porosity ",
                     MetaPhysicL::raw_value(porosity_begin),
                     " is below the scalar porosity floor ",
                     raw_porosity_floor,
                     ".");

    porosity_begin = porosity_floor;
  }

  if (porosity_begin >= 1.0)
    mooseException("In ",
                   this->_name,
                   ": inadmissible beginning-of-substep porosity ",
                   MetaPhysicL::raw_value(porosity_begin),
                   ".");

  return porosity_begin;
}

template <bool is_ad, unsigned int N>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::denseLimitActive(
    const LocalSolveContext<1> & context) const
{
  /*
   * At the zero-porosity lower bound the spherical LPS surface reduces exactly to dense J2
   * Norton creep. Do not carry that limit through the porous p-q-f active set: the porosity and
   * hydrostatic LPS derivatives are then physically inactive and only add numerical conditioning
   * to an otherwise one-dimensional deviatoric return.
   *
   * Use the same lower-bound tolerance as the active-set initialization. This also prevents tiny
   * roundoff-level positive porosities generated by an exactly isochoric dense update from
   * needlessly switching back into the porous solve on the next step.
   */
  return MetaPhysicL::raw_value(context.porosity_floor[0]) == 0.0 &&
         MetaPhysicL::raw_value(context.pore_porosity_begin[0]) <= _porosity_bound_tolerance;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluateDenseLimitPoint(
    const GenericReal<is_ad> & q, const LocalSolveContext<1> & context) const
{
  using std::pow;

  auto point = LocalPoint<1>{};
  point.floor_active[0] = true;
  point.pore_porosity[0] = 0.0;
  point.inelastic_strain_increment.zero();
  const auto elasticity_state =
      evaluatePorosityElasticity(context.elasticity_tensor, point.pore_porosity[0]);

  const auto has_deviatoric_direction =
      context.trial_equiv_stress > this->_minimum_stress_magnitude;

  point.q = has_deviatoric_direction ? q : GenericReal<is_ad>(0.0);

  auto dev_direction = GenericRankTwoTensor<is_ad>();
  dev_direction.zero();
  if (has_deviatoric_direction)
    dev_direction = context.trial_dev_stress / context.trial_equiv_stress;

  auto creep_rate = GenericReal<is_ad>(0.0);
  auto dcreep_rate_dq = GenericReal<is_ad>(0.0);
  if (has_deviatoric_direction)
    for (auto law_index = std::size_t{0}; law_index < _creep_laws.size(); ++law_index)
    {
      const auto coefficient = creepCoefficient(law_index);
      if (MetaPhysicL::raw_value(coefficient) == 0.0)
        continue;

      const auto & law = _creep_laws[law_index];
      creep_rate += computeCreepRate(law, coefficient, point.q);
      if (law.power == 1.0)
        dcreep_rate_dq += coefficient;
      else if (law.power == 3.0)
        dcreep_rate_dq += 3.0 * coefficient * Utility::pow<2>(point.q);
      else
        dcreep_rate_dq += law.power * coefficient * pow(point.q, law.power - 1.0);
    }

  point.effective_inelastic_strain_increment = creep_rate * this->constitutiveTimeStep();
  point.inelastic_strain_increment =
      dev_direction * (1.5 * point.effective_inelastic_strain_increment);
  point.substep_control_inelastic_strain_increment =
      std::abs(MetaPhysicL::raw_value(point.effective_inelastic_strain_increment));

  const auto total_elastic_strain = context.elastic_strain_old +
                                    context.trial_elastic_strain_increment -
                                    point.inelastic_strain_increment;
  const auto stress_calculated = elasticity_state.tensor * total_elastic_strain;
  const auto p_calculated = stress_calculated.trace() / 3.0;
  const auto dev_stress_calculated = stress_calculated.deviatoric();
  const auto q_calculated = has_deviatoric_direction
                                ? 1.5 * dev_direction.doubleContraction(dev_stress_calculated)
                                : GenericReal<is_ad>(0.0);

  point.p = p_calculated;
  point.hydrostatic_stress = localHydrostaticStress(point.p, point.pore_porosity);
  point.residual[P_INDEX] = 0.0;
  point.residual[Q_INDEX] = has_deviatoric_direction ? point.q - q_calculated : point.q;
  point.residual[POROSITY_INDEX] = point.pore_porosity[0];

  point.jacobian[P_INDEX][P_INDEX] = 1.0;
  point.jacobian[POROSITY_INDEX][POROSITY_INDEX] = 1.0;

  if (has_deviatoric_direction)
  {
    const auto dinelastic_dq =
        dev_direction * (1.5 * this->constitutiveTimeStep() * dcreep_rate_dq);
    const auto elastic_response = elasticity_state.tensor * dinelastic_dq;

    point.jacobian[P_INDEX][Q_INDEX] = elastic_response.trace() / 3.0;
    point.jacobian[Q_INDEX][Q_INDEX] =
        1.0 + 1.5 * dev_direction.doubleContraction(elastic_response.deviatoric());
  }
  else
    point.jacobian[Q_INDEX][Q_INDEX] = 1.0;

  return point;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveDenseLimit(
    const LocalSolveContext<1> & context) const
{
  using std::abs;
  using std::max;
  using std::min;

  if (context.trial_equiv_stress <= this->_minimum_stress_magnitude)
    return evaluateDenseLimitPoint(GenericReal<is_ad>(0.0), context);

  auto q = context.trial_equiv_stress;
  auto point = evaluateDenseLimitPoint(q, context);
  const auto q_scale = max({abs(MetaPhysicL::raw_value(context.trial_equiv_stress)),
                            this->_minimum_stress_magnitude,
                            1.0});

  // The dense scalar solve is inexpensive, so solve it at least this tightly even when the
  // general porous local tolerance is looser.
  const auto tolerance = min(_local_newton_tolerance, 1.0e-12);
  auto converged = false;

  for (auto iteration = 0u; iteration < _local_newton_max_iterations; ++iteration)
  {
    validateFiniteLocalPoint(point, "dense-limit Newton iteration");
    const auto residual = MetaPhysicL::raw_value(point.residual[Q_INDEX]);
    if (abs(residual) / q_scale <= tolerance)
    {
      converged = true;
      break;
    }

    const auto jacobian = MetaPhysicL::raw_value(point.jacobian[Q_INDEX][Q_INDEX]);
    if (!std::isfinite(jacobian) || jacobian <= 0.0)
      mooseException(
          "In ", this->_name, ": invalid dense-limit J2 local Jacobian dRq/dq = ", jacobian, ".");

    const auto correction = -point.residual[Q_INDEX] / jacobian;
    auto alpha = Real(1.0);
    auto q_candidate = q + correction;

    while (MetaPhysicL::raw_value(q_candidate) < 0.0 &&
           alpha > std::numeric_limits<Real>::epsilon())
    {
      alpha *= 0.5;
      q_candidate = q + alpha * correction;
    }

    if (MetaPhysicL::raw_value(q_candidate) < 0.0)
      mooseException("In ", this->_name, ": dense-limit J2 Newton could not retain q >= 0.");

    q = q_candidate;
    point = evaluateDenseLimitPoint(q, context);
  }

  if (!converged)
  {
    const auto residual = abs(MetaPhysicL::raw_value(point.residual[Q_INDEX])) / q_scale;
    if (residual > tolerance)
      mooseException("In ",
                     this->_name,
                     ": dense-limit J2 local Newton failed to converge in ",
                     _local_newton_max_iterations,
                     " iterations. Final scaled residual = ",
                     residual,
                     ".");
  }

  if constexpr (is_ad)
  {
    /*
     * The Newton value is already converged. Project only its AD sensitivity onto the exact
     * implicit scalar solution Rq(q,z)=0. Dividing by the raw local Jacobian is intentional:
     *
     *   dq/dz <- dq/dz - (dRq/dz) / (dRq/dq),
     *
     * while subtracting the raw correction leaves the converged q value unchanged.
     */
    const auto jacobian = MetaPhysicL::raw_value(point.jacobian[Q_INDEX][Q_INDEX]);
    if (!std::isfinite(jacobian) || jacobian <= 0.0)
      mooseException("In ",
                     this->_name,
                     ": invalid dense-limit J2 local Jacobian during AD sensitivity projection: ",
                     jacobian,
                     ".");

    const auto correction = -point.residual[Q_INDEX] / jacobian;
    q += correction - MetaPhysicL::raw_value(correction);
    point = evaluateDenseLimitPoint(q, context);
  }

  validateFiniteLocalPoint(point, "dense-limit final consistency check");
  return point;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::verifyReducedConvergedPoint(
    const LocalSolveResult & reduced, const LocalSolveContext<1> & context)
{
  using std::abs;

  auto verified =
      evaluateLocalPoint(reduced.point.coordinates(), context, std::array<bool, 1>{false});
  validateFiniteLocalPoint(verified, "final reduced-porosity consistency check");
  const auto mechanical_norm =
      physicalMechanicalResidualNorm(verified.residual,
                                     context.mechanical_convergence_scale,
                                     _local_newton_absolute_stress_tolerance,
                                     context.reduced_final_tolerance);
  const auto porosity_residual_magnitude =
      abs(MetaPhysicL::raw_value(verified.residual[POROSITY_INDEX])) /
      context.porosity_convergence_scale[0];

  if (mechanical_norm > context.reduced_final_tolerance)
    mooseException("In ",
                   this->_name,
                   ": final reduced-porosity mechanical consistency check failed with physically "
                   "scaled "
                   "Rp-Rq norm = ",
                   mechanical_norm,
                   ".");

  if (porosity_residual_magnitude > _local_newton_stagnation_tolerance &&
      reduced.porosity_error_bound > _porosity_bound_tolerance)
    mooseException("In ",
                   this->_name,
                   ": final reduced-porosity consistency check failed. Scaled |Rf| = ",
                   porosity_residual_magnitude,
                   ", porosity error bound = ",
                   reduced.porosity_error_bound,
                   ".");

  return verified;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::impliedPorosity(const LocalPoint<1> & point) const
{
  return point.pore_porosity[0] - point.residual[POROSITY_INDEX];
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::reducedPorosityResidual(
    const LocalPoint<1> & point) const
{
  return MetaPhysicL::raw_value(point.residual[POROSITY_INDEX]);
}

template <bool is_ad, unsigned int N>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::reducedPointConverged(
    const LocalPoint<1> & point, const LocalSolveContext<1> & context) const
{
  using std::abs;

  const auto mechanical_norm =
      physicalMechanicalResidualNorm(point.residual,
                                     context.mechanical_convergence_scale,
                                     _local_newton_absolute_stress_tolerance,
                                     context.reduced_final_tolerance);
  const auto scaled_porosity_residual = MetaPhysicL::raw_value(point.residual[POROSITY_INDEX]) /
                                        context.porosity_convergence_scale[0];
  if (!std::isfinite(scaled_porosity_residual))
    return false;

  const auto porosity_residual_magnitude = abs(scaled_porosity_residual);

  return mechanical_norm <= context.reduced_final_tolerance &&
         porosity_residual_magnitude <= _local_newton_stagnation_tolerance;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveReducedPoint(
    const LocalCoordinates<1> & seed,
    const LocalSolveContext<1> & context,
    Real & best_abs_rf_scaled)
{
  using std::abs;

  auto point =
      solveMechanicalAtFixedPorosity(seed, {false}, context.reduced_probe_tolerance, context);
  if (!point)
    return std::nullopt;

  const auto initial_reduced_residual = reducedPorosityResidual(*point);
  if (!std::isfinite(initial_reduced_residual))
    return std::nullopt;

  auto scaled_residual_magnitude =
      abs(initial_reduced_residual) / context.porosity_convergence_scale[0];

  /*
   * A near-root probe must be projected onto the tightly equilibrated mechanical manifold before
   * its reduced residual is used for convergence and safeguarded bracket decisions.
   */
  if (scaled_residual_magnitude <= context.reduced_probe_tolerance)
  {
    auto tight = solveMechanicalAtFixedPorosity(
        point->coordinates(), {false}, context.reduced_final_tolerance, context);
    if (!tight)
      return std::nullopt;

    point = tight;
    const auto tightened_reduced_residual = reducedPorosityResidual(*point);
    if (!std::isfinite(tightened_reduced_residual))
      return std::nullopt;
    scaled_residual_magnitude =
        abs(tightened_reduced_residual) / context.porosity_convergence_scale[0];
  }

  best_abs_rf_scaled = std::min(best_abs_rf_scaled, scaled_residual_magnitude);

  return point;
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalCoordinates<1>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::reducedBracketMidpoint(
    const LocalPoint<1> & lower, const LocalPoint<1> & upper) const
{
  const auto f_lower = MetaPhysicL::raw_value(lower.pore_porosity[0]);
  const auto f_upper = MetaPhysicL::raw_value(upper.pore_porosity[0]);
  const auto bracket_width = f_upper - f_lower;

  auto fraction = 0.5;
  auto f_mid = 0.5 * (lower.pore_porosity[0] + upper.pore_porosity[0]);

  if (f_lower > 0.0 && f_upper / f_lower > 4.0)
  {
    const auto f_mid_raw = std::sqrt(f_lower * f_upper);
    f_mid = f_mid_raw;
    fraction = (f_mid_raw - f_lower) / bracket_width;
  }

  return LocalCoordinates<1>{
      lower.p + fraction * (upper.p - lower.p), lower.q + fraction * (upper.q - lower.q), {f_mid}};
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::ReducedPorosityTangent>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeReducedPorosityTangent(
    const LocalJacobian<1> & jacobian) const
{
  const auto mechanical_jacobian = FixedMatrix<GenericReal<is_ad>, 2>{
      {{jacobian[P_INDEX][P_INDEX], jacobian[P_INDEX][Q_INDEX]},
       {jacobian[Q_INDEX][P_INDEX], jacobian[Q_INDEX][Q_INDEX]}}};
  const auto porosity_coupling = FixedVector<GenericReal<is_ad>, 2>{
      jacobian[P_INDEX][POROSITY_INDEX], jacobian[Q_INDEX][POROSITY_INDEX]};
  auto mechanical_response = FixedVector<GenericReal<is_ad>, 2>{};

  if (!solveLinearSystem(mechanical_jacobian, porosity_coupling, mechanical_response))
    return std::nullopt;

  auto tangent = ReducedPorosityTangent{};
  tangent.dp_df = -mechanical_response[0];
  tangent.dq_df = -mechanical_response[1];
  tangent.drhat_df = jacobian[POROSITY_INDEX][POROSITY_INDEX] -
                     jacobian[POROSITY_INDEX][P_INDEX] * mechanical_response[0] -
                     jacobian[POROSITY_INDEX][Q_INDEX] * mechanical_response[1];

  if (!std::isfinite(MetaPhysicL::raw_value(tangent.drhat_df)))
    return std::nullopt;

  return tangent;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::recoverReducedPorosityRootBeforeFold(
    ReducedPorosityBracket & bracket,
    const LocalPoint<1> & fold_upper,
    const LocalSolveContext<1> & context,
    Real & best_abs_rf_scaled)
{
  using std::abs;
  using std::max;
  using std::min;

  auto tangent_lower_point = bracket.lower;
  auto tangent_upper_point = fold_upper;
  const auto tangent_lower = computeReducedPorosityTangent(tangent_lower_point.jacobian);
  const auto tangent_upper = computeReducedPorosityTangent(tangent_upper_point.jacobian);
  if (!tangent_lower || !tangent_upper)
    return std::nullopt;

  auto slope_lower = MetaPhysicL::raw_value(tangent_lower->drhat_df);
  auto slope_upper = MetaPhysicL::raw_value(tangent_upper->drhat_df);
  if (!(slope_lower > 0.0) || !(slope_upper <= 0.0))
    return std::nullopt;

  auto best_fold_point =
      abs(slope_lower) <= abs(slope_upper) ? tangent_lower_point : tangent_upper_point;
  auto best_fold_slope = abs(slope_lower) <= abs(slope_upper) ? slope_lower : slope_upper;

  const auto record_root_bracket = [&](const LocalPoint<1> & lower, const LocalPoint<1> & upper)
  {
    bracket.lower = lower;
    bracket.upper = upper;
  };

  const auto fold_tolerance =
      max(_porosity_bound_tolerance,
          1.0e-8 * max({abs(MetaPhysicL::raw_value(tangent_lower_point.pore_porosity[0])),
                        abs(MetaPhysicL::raw_value(tangent_upper_point.pore_porosity[0])),
                        MetaPhysicL::raw_value(context.porosity_floor[0])}));

  for (auto iteration = 0u; iteration < _reduced_porosity_root_max_iterations; ++iteration)
  {
    const auto lower_f = MetaPhysicL::raw_value(tangent_lower_point.pore_porosity[0]);
    const auto upper_f = MetaPhysicL::raw_value(tangent_upper_point.pore_porosity[0]);
    const auto width = upper_f - lower_f;
    if (!(width > fold_tolerance))
      break;

    auto fraction = slope_lower / (slope_lower - slope_upper);
    if (!std::isfinite(fraction))
      fraction = 0.5;
    const auto minimum_fraction = min(0.1, max(1.0e-6, fold_tolerance / width));
    fraction = min(1.0 - minimum_fraction, max(minimum_fraction, fraction));

    auto f_probe = lower_f + fraction * width;
    auto probe_seed = LocalCoordinates<1>{
        tangent_lower_point.p + fraction * (tangent_upper_point.p - tangent_lower_point.p),
        tangent_lower_point.q + fraction * (tangent_upper_point.q - tangent_lower_point.q),
        {f_probe}};

    auto probe_result = solveReducedPoint(probe_seed, context, best_abs_rf_scaled);

    if (!probe_result)
    {
      fraction = 0.5;
      f_probe = lower_f + fraction * width;
      probe_seed = LocalCoordinates<1>{0.5 * (tangent_lower_point.p + tangent_upper_point.p),
                                       0.5 * (tangent_lower_point.q + tangent_upper_point.q),
                                       {f_probe}};
      probe_result = solveReducedPoint(probe_seed, context, best_abs_rf_scaled);
      if (!probe_result)
        return std::nullopt;
    }

    const auto & probe_point = *probe_result;
    const auto residual = reducedPorosityResidual(probe_point);
    if (!std::isfinite(residual))
      return std::nullopt;

    if (reducedPointConverged(probe_point, context))
      return probe_point;

    const auto probe_tangent = computeReducedPorosityTangent(probe_point.jacobian);
    if (!probe_tangent)
      return std::nullopt;

    const auto probe_slope = MetaPhysicL::raw_value(probe_tangent->drhat_df);

    if (abs(probe_slope) < abs(best_fold_slope))
    {
      best_fold_point = probe_point;
      best_fold_slope = probe_slope;
    }

    if (this->_verbose)
      Moose::out << "Reduced porosity fold search: iteration = " << iteration
                 << " f = " << MetaPhysicL::raw_value(probe_point.pore_porosity[0])
                 << " Rf/scale = " << residual / context.porosity_convergence_scale[0]
                 << " dRhat_f/df = " << probe_slope << std::endl;

    if (residual >= 0.0)
    {
      record_root_bracket(tangent_lower_point, probe_point);
      return std::nullopt;
    }

    if (probe_slope > 0.0)
    {
      tangent_lower_point = probe_point;
      slope_lower = probe_slope;
    }
    else
    {
      tangent_upper_point = probe_point;
      slope_upper = probe_slope;
    }
  }

  const auto fold_residual = reducedPorosityResidual(best_fold_point);

  if (this->_verbose)
    Moose::out << "Reduced porosity fold search: local maximum estimate f = "
               << MetaPhysicL::raw_value(best_fold_point.pore_porosity[0])
               << " Rf/scale = " << fold_residual / context.porosity_convergence_scale[0]
               << " dRhat_f/df = " << best_fold_slope
               << (fold_residual >= 0.0 ? "; lower root is bracketed."
                                        : "; maximum remains below zero.")
               << std::endl;

  if (fold_residual >= 0.0 && MetaPhysicL::raw_value(best_fold_point.pore_porosity[0]) >
                                  MetaPhysicL::raw_value(tangent_lower_point.pore_porosity[0]))
    record_root_bracket(tangent_lower_point, best_fold_point);

  return std::nullopt;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<1>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::discoverReducedPorosityBracket(
    ReducedPorosityBracket & bracket,
    const LocalSolveContext<1> & context,
    Real & best_abs_rf_scaled)
{
  using std::max;
  using std::min;
  using std::sqrt;

  const auto porosity_begin = MetaPhysicL::raw_value(context.pore_porosity_begin[0]);
  const auto porosity_floor = MetaPhysicL::raw_value(context.porosity_floor[0]);
  const auto initial_f = MetaPhysicL::raw_value(bracket.lower.pore_porosity[0]);
  const auto initial_distance = max({porosity_floor,
                                     10.0 * _porosity_bound_tolerance,
                                     porosity_begin - porosity_floor,
                                     initial_f - porosity_floor,
                                     1.0e-16});
  const auto search_target = reducedPorositySearchTarget();
  constexpr auto maximum_probe_porosity = Real(0.95);

  /*
   * Search upward by continuation from the last mechanically equilibrated point. Use the exact
   * Schur-complement tangent to predict the reduced root, then bound that prediction by geometric
   * growth and an optional model-specific waypoint. This avoids the implicit unit-tangent
   * assumption in f-Rf, which becomes unreliable under strong pore-growth feedback.
   *
   * A failed fixed-f mechanical solve defines an upper continuation boundary. Backtrack between
   * that failed target and the last successful lower point rather than expanding farther away.
   */
  std::optional<Real> failed_probe;
  auto retry_failed_probe = false;

  const auto continuation_midpoint = [&](const Real lower, const Real upper)
  {
    if (lower > 0.0 && upper / lower > 4.0)
      return sqrt(lower * upper);
    return 0.5 * (lower + upper);
  };

  for (auto probe = 0u; probe < _reduced_porosity_max_probes; ++probe)
  {
    const auto lower_f = MetaPhysicL::raw_value(bracket.lower.pore_porosity[0]);
    auto f_probe = lower_f;
    auto probing_failed_target = false;

    if (failed_probe)
    {
      probing_failed_target = retry_failed_probe;
      f_probe =
          probing_failed_target ? *failed_probe : continuation_midpoint(lower_f, *failed_probe);
    }
    else
    {
      const auto tangent = computeReducedPorosityTangent(bracket.lower.jacobian);
      if (!tangent || MetaPhysicL::raw_value(tangent->drhat_df) <= 0.0)
      {
        if (this->_verbose)
          Moose::out << "Reduced porosity continuation stopped: invalid or nonpositive "
                        "dRhat_f/df. Requesting timestep cut."
                     << std::endl;
        return std::nullopt;
      }

      const auto drhat_df = MetaPhysicL::raw_value(tangent->drhat_df);
      const auto lower_residual = reducedPorosityResidual(bracket.lower);
      const auto f_newton = bracket.lower.pore_porosity[0] - lower_residual / tangent->drhat_df;
      const auto newton_target = MetaPhysicL::raw_value(f_newton);
      if (!std::isfinite(newton_target) || !(newton_target > lower_f))
      {
        if (this->_verbose)
          Moose::out << "Reduced porosity continuation stopped: Schur-Newton target does not "
                        "advance on the positive-slope branch. lower f = "
                     << lower_f << " target f = " << newton_target << " dRhat_f/df = " << drhat_df
                     << std::endl;
        return std::nullopt;
      }

      const auto distance_from_floor = max(lower_f - porosity_floor, initial_distance);
      const auto trust_target =
          min(porosity_floor + _reduced_porosity_probe_growth * distance_from_floor,
              maximum_probe_porosity);
      f_probe = min(newton_target, trust_target);
      if (search_target && *search_target > lower_f && *search_target < f_probe)
      {
        f_probe = *search_target;
        if (this->_verbose)
          Moose::out << "Reduced porosity continuation: model-specific waypoint f = " << f_probe
                     << std::endl;
      }
    }

    if (!(f_probe > lower_f))
      break;

    const auto probe_seed = LocalCoordinates<1>{bracket.lower.p, bracket.lower.q, {f_probe}};

    const auto probe_result = solveReducedPoint(probe_seed, context, best_abs_rf_scaled);
    if (!probe_result)
    {
      if (!probing_failed_target)
        failed_probe = f_probe;
      retry_failed_probe = false;

      if (this->_verbose)
        Moose::out << "Reduced porosity probe failed; backtracking:"
                   << " lower f = " << lower_f << " failed f = " << f_probe << std::endl;

      continue;
    }

    const auto & probe_point = *probe_result;
    const auto residual = reducedPorosityResidual(probe_point);
    if (!std::isfinite(residual))
      return std::nullopt;

    if (this->_verbose)
      Moose::out << "Reduced porosity probe:"
                 << " f = " << MetaPhysicL::raw_value(probe_point.pore_porosity[0])
                 << " p = " << MetaPhysicL::raw_value(probe_point.p)
                 << " q = " << MetaPhysicL::raw_value(probe_point.q)
                 << " Rf/scale = " << residual / context.porosity_convergence_scale[0] << std::endl;

    if (reducedPointConverged(probe_point, context))
    {
      if (this->_verbose)
        Moose::out << "Reduced porosity root: converged by continuation probe residual. f = "
                   << MetaPhysicL::raw_value(probe_point.pore_porosity[0])
                   << " |Rf|/scale = " << std::abs(residual) / context.porosity_convergence_scale[0]
                   << std::endl;
      return probe_point;
    }

    if (residual >= 0.0)
    {
      bracket.upper = probe_point;
      return std::nullopt;
    }

    /*
     * A positive-to-nonpositive Schur slope means the reduced residual has a local maximum between
     * the last negative-residual point and this probe. Locate that fold instead of immediately
     * requesting a global timestep cut. If Rhat_f reaches zero before the maximum, the lower FREE
     * root is continuation-connected and can be solved with the ordinary reduced bracket solver.
     */
    const auto lower_tangent = computeReducedPorosityTangent(bracket.lower.jacobian);
    const auto probe_tangent = computeReducedPorosityTangent(probe_point.jacobian);
    if (lower_tangent && probe_tangent && MetaPhysicL::raw_value(lower_tangent->drhat_df) > 0.0 &&
        MetaPhysicL::raw_value(probe_tangent->drhat_df) <= 0.0)
    {
      if (const auto root = recoverReducedPorosityRootBeforeFold(
              bracket, probe_point, context, best_abs_rf_scaled))
        return root;

      return std::nullopt;
    }

    bracket.lower = probe_point;
    if (failed_probe)
    {
      if (probing_failed_target)
      {
        failed_probe.reset();
        retry_failed_probe = false;
      }
      else
        retry_failed_probe = true;
    }
  }

  return std::nullopt;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LocalSolveResult>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveReducedPorosityBracket(
    ReducedPorosityBracket & bracket,
    const LocalSolveContext<1> & context,
    Real & best_abs_rf_scaled)
{
  using std::abs;
  using std::min;

  mooseAssert(bracket.upper, "Reduced porosity root solve requires a complete bracket.");

  /*
   * porosity_bound_tolerance is an active-set tolerance, not by itself a sufficiently tight root
   * tolerance when Rhat_f is steep. Also require the bracket error to be small relative to the
   * scaled porosity residual tolerance before accepting width as the convergence certificate.
   */
  const auto bracket_tolerance =
      min(_porosity_bound_tolerance,
          0.1 * context.porosity_convergence_scale[0] * _local_newton_stagnation_tolerance);

  const auto update_best = [&](const LocalPoint<1> & candidate)
  {
    const auto scaled_porosity_residual =
        abs(reducedPorosityResidual(candidate)) / context.porosity_convergence_scale[0];
    best_abs_rf_scaled = std::min(best_abs_rf_scaled, scaled_porosity_residual);
  };

  const auto converged_result = [&](const LocalPoint<1> & candidate, const char * reason)
  {
    if (this->_verbose)
      Moose::out << "Reduced porosity root: converged by " << reason
                 << ". f = " << MetaPhysicL::raw_value(candidate.pore_porosity[0])
                 << " |Rf|/scale = "
                 << abs(reducedPorosityResidual(candidate)) / context.porosity_convergence_scale[0]
                 << std::endl;

    return LocalSolveResult{candidate};
  };

  const auto bracket_converged_result =
      [&](const Real bracket_width) -> std::optional<LocalSolveResult>
  {
    const auto lower_residual = abs(reducedPorosityResidual(bracket.lower));
    const auto upper_residual = abs(reducedPorosityResidual(*bracket.upper));
    const auto & candidate = lower_residual <= upper_residual ? bracket.lower : *bracket.upper;

    const auto polished = solveMechanicalAtFixedPorosity(
        candidate.coordinates(), {false}, context.reduced_final_tolerance, context);
    if (!polished)
      return std::nullopt;

    update_best(*polished);
    if (reducedPointConverged(*polished, context))
      return converged_result(*polished, "residual after bracket polish");

    if (this->_verbose)
      Moose::out << "Reduced porosity root: converged by bracket width. f = "
                 << MetaPhysicL::raw_value(polished->pore_porosity[0])
                 << " porosity error bound = " << bracket_width << " |Rf|/scale = "
                 << abs(reducedPorosityResidual(*polished)) / context.porosity_convergence_scale[0]
                 << std::endl;

    return LocalSolveResult{*polished, false, bracket_width};
  };

  /* Tighten both bracket endpoints before treating their signs as the reduced function. */
  const auto tight_lower = solveMechanicalAtFixedPorosity(
      bracket.lower.coordinates(), {false}, context.reduced_final_tolerance, context);
  const auto tight_upper = solveMechanicalAtFixedPorosity(
      bracket.upper->coordinates(), {false}, context.reduced_final_tolerance, context);
  if (!tight_lower || !tight_upper)
    return std::nullopt;

  bracket.lower = *tight_lower;
  bracket.upper = *tight_upper;
  update_best(bracket.lower);
  update_best(*bracket.upper);

  if (reducedPointConverged(bracket.lower, context))
    return converged_result(bracket.lower, "residual");
  if (reducedPointConverged(*bracket.upper, context))
    return converged_result(*bracket.upper, "residual");

  auto lower_residual = reducedPorosityResidual(bracket.lower);
  auto upper_residual = reducedPorosityResidual(*bracket.upper);
  if (lower_residual >= 0.0 || upper_residual <= 0.0)
    return std::nullopt;

  /*
   * Use the Schur predictor while it is productive. Near the residual floor, force midpoint
   * contraction so the sign-changing bracket itself provides a robust termination certificate.
   */
  for (auto root_iteration = 0u; root_iteration < _reduced_porosity_root_max_iterations;
       ++root_iteration)
  {
    const auto & upper = *bracket.upper;
    const auto f_lower = MetaPhysicL::raw_value(bracket.lower.pore_porosity[0]);
    const auto f_upper = MetaPhysicL::raw_value(upper.pore_porosity[0]);
    const auto bracket_width = f_upper - f_lower;
    if (bracket_width <= 0.0)
      return std::nullopt;

    if (bracket_width <= bracket_tolerance)
      return bracket_converged_result(bracket_width);

    lower_residual = reducedPorosityResidual(bracket.lower);
    upper_residual = reducedPorosityResidual(upper);
    const auto use_lower = abs(lower_residual) <= abs(upper_residual);
    const auto & base = use_lower ? bracket.lower : upper;

    auto mid_coordinates = reducedBracketMidpoint(bracket.lower, upper);
    auto used_newton_predictor = false;

    const auto near_residual_floor =
        best_abs_rf_scaled <= 10.0 * _local_newton_stagnation_tolerance;
    if (!near_residual_floor)
    {
      const auto tangent = computeReducedPorosityTangent(base.jacobian);
      if (tangent)
      {
        const auto f_newton =
            base.pore_porosity[0] - base.residual[POROSITY_INDEX] / tangent->drhat_df;
        const auto f_newton_raw = MetaPhysicL::raw_value(f_newton);
        const auto margin = 0.1 * bracket_width;

        if (std::isfinite(f_newton_raw) && f_newton_raw > f_lower + margin &&
            f_newton_raw < f_upper - margin)
        {
          mid_coordinates.pore_porosity[0] = f_newton;
          const auto delta_f = mid_coordinates.pore_porosity[0] - base.pore_porosity[0];
          mid_coordinates.p = base.p + tangent->dp_df * delta_f;
          mid_coordinates.q = base.q + tangent->dq_df * delta_f;
          used_newton_predictor = true;
        }
      }
    }

    auto mid_result = solveReducedPoint(mid_coordinates, context, best_abs_rf_scaled);

    if (!mid_result && used_newton_predictor)
    {
      mid_coordinates = reducedBracketMidpoint(bracket.lower, upper);
      mid_result = solveReducedPoint(mid_coordinates, context, best_abs_rf_scaled);
      used_newton_predictor = false;
    }

    if (!mid_result)
      return std::nullopt;

    const auto & mid = *mid_result;
    const auto residual = reducedPorosityResidual(mid);

    if (this->_verbose)
      Moose::out << "Reduced porosity root:"
                 << " iteration = " << root_iteration
                 << " f = " << MetaPhysicL::raw_value(mid.pore_porosity[0])
                 << " Rf/scale = " << residual / context.porosity_convergence_scale[0]
                 << " bracket width = " << bracket_width
                 << " used Newton = " << used_newton_predictor << std::endl;

    if (reducedPointConverged(mid, context))
      return converged_result(mid, "residual");

    if (residual < 0.0)
      bracket.lower = mid;
    else
      bracket.upper = mid;
  }

  const auto final_width =
      MetaPhysicL::raw_value(bracket.upper->pore_porosity[0] - bracket.lower.pore_porosity[0]);
  if (final_width > 0.0 && final_width <= bracket_tolerance)
    return bracket_converged_result(final_width);

  return std::nullopt;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LocalSolveResult>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveReducedPorosityDownward(
    LocalPoint<1> upper, const LocalSolveContext<1> & context, Real & best_abs_rf_scaled)
{
  using std::max;
  using std::min;
  using std::sqrt;

  const auto porosity_floor = MetaPhysicL::raw_value(context.porosity_floor[0]);
  const auto porosity_begin =
      max(porosity_floor, MetaPhysicL::raw_value(context.pore_porosity_begin[0]));

  const auto downward_target = [&](const LocalPoint<1> & positive_point)
  {
    const auto current_f = MetaPhysicL::raw_value(positive_point.pore_porosity[0]);
    const auto lower_waypoint =
        current_f > porosity_begin + _porosity_bound_tolerance ? porosity_begin : porosity_floor;
    const auto implied_f = MetaPhysicL::raw_value(impliedPorosity(positive_point));

    if (!std::isfinite(implied_f) || implied_f >= current_f - _porosity_bound_tolerance)
      return lower_waypoint;

    return max(lower_waypoint, implied_f);
  };

  auto target_f = downward_target(upper);
  for (auto probe = 0u; probe < _reduced_porosity_max_probes; ++probe)
  {
    const auto current_f = MetaPhysicL::raw_value(upper.pore_porosity[0]);
    if (current_f <= porosity_floor + _porosity_bound_tolerance)
      return LocalSolveResult{upper, true};

    target_f = max(porosity_floor, min(target_f, current_f));
    if (target_f >= current_f - _porosity_bound_tolerance)
      target_f = porosity_floor;

    auto f_probe = target_f;
    if (target_f > 0.0 && current_f / target_f > 4.0)
      f_probe = sqrt(current_f * target_f);

    const auto probe_seed = LocalCoordinates<1>{upper.p, upper.q, {f_probe}};
    const auto probe_result = solveReducedPoint(probe_seed, context, best_abs_rf_scaled);

    if (!probe_result)
    {
      /* Backtrack toward the last mechanically solved positive-residual point. */
      target_f = f_probe > 0.0 && current_f / f_probe > 4.0 ? sqrt(current_f * f_probe)
                                                            : 0.5 * (current_f + f_probe);
      continue;
    }

    const auto & probe_point = *probe_result;
    const auto residual = reducedPorosityResidual(probe_point);

    if (this->_verbose)
      Moose::out << "Reduced porosity downward probe:"
                 << " f = " << MetaPhysicL::raw_value(probe_point.pore_porosity[0])
                 << " p = " << MetaPhysicL::raw_value(probe_point.p)
                 << " q = " << MetaPhysicL::raw_value(probe_point.q)
                 << " Rf/scale = " << residual / context.porosity_convergence_scale[0] << std::endl;

    if (reducedPointConverged(probe_point, context))
      return LocalSolveResult{probe_point};

    if (residual <= 0.0)
    {
      auto bracket = ReducedPorosityBracket(probe_point);
      bracket.upper = upper;
      return solveReducedPorosityBracket(bracket, context, best_abs_rf_scaled);
    }

    upper = probe_point;
    if (upper.pore_porosity[0] <= context.porosity_floor[0] + _porosity_bound_tolerance)
      return LocalSolveResult{upper, true};

    target_f = downward_target(upper);
  }

  return std::nullopt;
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LocalSolveResult>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveReducedPorosityUpward(
    const LocalPoint<1> & lower, const LocalSolveContext<1> & context, Real & best_abs_rf_scaled)
{
  const auto lower_residual = reducedPorosityResidual(lower);
  const auto initial_tangent = computeReducedPorosityTangent(lower.jacobian);
  const auto nan = std::numeric_limits<Real>::quiet_NaN();
  const auto initial_dp_df = initial_tangent ? MetaPhysicL::raw_value(initial_tangent->dp_df) : nan;
  const auto initial_dq_df = initial_tangent ? MetaPhysicL::raw_value(initial_tangent->dq_df) : nan;
  const auto initial_drhat_df =
      initial_tangent ? MetaPhysicL::raw_value(initial_tangent->drhat_df) : nan;
  auto initial_newton_target_f = nan;
  if (initial_tangent && initial_drhat_df != 0.0)
    initial_newton_target_f =
        MetaPhysicL::raw_value(lower.pore_porosity[0] - lower_residual / initial_tangent->drhat_df);

  if (this->_verbose)
    Moose::out << "Reduced porosity tangent:"
               << " valid = " << initial_tangent.has_value() << " dp/df = " << initial_dp_df
               << " dq/df = " << initial_dq_df << " dRhat_f/df = " << initial_drhat_df
               << " Newton target f = " << initial_newton_target_f << std::endl;

  auto bracket = ReducedPorosityBracket(lower);
  if (!initial_tangent || initial_drhat_df <= 0.0)
  {
    using std::max;
    using std::min;

    const auto lower_f = MetaPhysicL::raw_value(lower.pore_porosity[0]);
    const auto porosity_begin = MetaPhysicL::raw_value(context.pore_porosity_begin[0]);
    const auto porosity_floor = MetaPhysicL::raw_value(context.porosity_floor[0]);
    const auto initial_distance = max({porosity_floor,
                                       10.0 * _porosity_bound_tolerance,
                                       porosity_begin - porosity_floor,
                                       lower_f - porosity_floor,
                                       1.0e-16});
    const auto trust_target =
        min(porosity_floor + _reduced_porosity_probe_growth * initial_distance, Real(0.95));
    const auto search_target = reducedPorositySearchTarget();

    auto probe_f = trust_target;
    if (search_target && *search_target > lower_f && *search_target < probe_f)
      probe_f = *search_target;

    if (this->_verbose)
    {
      Moose::out << "Reduced porosity tangent is nonpositive or invalid; trying one bounded "
                    "upward diagnostic probe before requesting a timestep cut. lower f = "
                 << lower_f << " probe f = " << probe_f << " trust target f = " << trust_target;
      if (search_target)
        Moose::out << " model-specific target f = " << *search_target;
      Moose::out << std::endl;
    }

    if (!(probe_f > lower_f + _porosity_bound_tolerance))
      return std::nullopt;

    const auto probe_seed = LocalCoordinates<1>{lower.p, lower.q, {probe_f}};
    const auto probe_result = solveReducedPoint(probe_seed, context, best_abs_rf_scaled);
    if (!probe_result)
      return std::nullopt;

    const auto & probe_point = *probe_result;
    const auto probe_residual = reducedPorosityResidual(probe_point);
    if (!std::isfinite(probe_residual))
      return std::nullopt;

    if (this->_verbose)
      Moose::out << "Reduced porosity fold probe: f = "
                 << MetaPhysicL::raw_value(probe_point.pore_porosity[0])
                 << " Rf/scale = " << probe_residual / context.porosity_convergence_scale[0]
                 << std::endl;

    if (reducedPointConverged(probe_point, context))
      return LocalSolveResult{probe_point};

    if (probe_residual >= 0.0)
    {
      bracket.upper = probe_point;
      return solveReducedPorosityBracket(bracket, context, best_abs_rf_scaled);
    }

    const auto probe_tangent = computeReducedPorosityTangent(probe_point.jacobian);
    if (!probe_tangent || MetaPhysicL::raw_value(probe_tangent->drhat_df) <= 0.0)
      return std::nullopt;

    bracket.lower = probe_point;
  }

  if (const auto root = discoverReducedPorosityBracket(bracket, context, best_abs_rf_scaled))
    return LocalSolveResult{*root};

  if (!bracket.complete())
    return std::nullopt;

  return solveReducedPorosityBracket(bracket, context, best_abs_rf_scaled);
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LocalSolveResult>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveReducedPorosity(
    const LocalPoint<1> & point,
    const LocalSolveContext<1> & context,
    bool & reduced_porosity_attempted)
{
  reduced_porosity_attempted = true;
  auto best_abs_rf_scaled = std::numeric_limits<Real>::infinity();

  /* First solve Rp = Rq = 0 at the current f before treating Rf as the reduced residual. */
  auto lower_result = solveReducedPoint(point.coordinates(), context, best_abs_rf_scaled);

  /*
   * At the actual floor the trial stress can occasionally be a better seed than a badly wandered
   * full-Newton state.
   */
  if (!lower_result)
  {
    const auto trial_seed =
        LocalCoordinates<1>{context.p_trial, context.trial_equiv_stress, point.pore_porosity};
    lower_result = solveReducedPoint(trial_seed, context, best_abs_rf_scaled);
  }

  if (!lower_result)
    return std::nullopt;

  const auto & lower = *lower_result;
  if (reducedPointConverged(lower, context))
    return LocalSolveResult{lower};

  const auto lower_residual = reducedPorosityResidual(lower);
  if (lower.pore_porosity[0] <= context.porosity_floor[0] + _porosity_bound_tolerance &&
      lower_residual > _porosity_bound_tolerance)
    return LocalSolveResult{lower, true};

  /*
   * The failed coupled point is not on Rp = Rq = 0, so only the mechanically equilibrated Rhat_f
   * determines the search direction. Positive Rhat_f searches downward toward the accepted
   * porosity/floor; negative Rhat_f continues upward along the mechanically equilibrated manifold.
   */
  return lower_residual > 0.0 ? solveReducedPorosityDownward(lower, context, best_abs_rf_scaled)
                              : solveReducedPorosityUpward(lower, context, best_abs_rf_scaled);
}

template <bool is_ad, unsigned int N>
bool
PorousViscoplasticityStressUpdateTempl<is_ad, N>::adaptiveSubstepRefinementAvailable() const
{
  if (!this->_adaptive_substepping || this->_maximum_number_substeps <= 1)
    return false;

  const auto global_dt = this->globalTimeStep();
  const auto constitutive_dt = this->constitutiveTimeStep();
  if (!std::isfinite(global_dt) || !std::isfinite(constitutive_dt) || global_dt <= 0.0 ||
      constitutive_dt <= 0.0)
    return false;

  const auto minimum_constitutive_dt = global_dt / this->_maximum_number_substeps;
  return constitutive_dt > minimum_constitutive_dt * (1.0 + 1.0e-12);
}

template <bool is_ad, unsigned int N>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LocalSolveResult>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::tryReducedPorosityRecovery(
    const LocalPoint<1> & point,
    const LocalSolveContext<1> & context,
    bool & reduced_porosity_attempted)
{
  if (point.floor_active[0] || reduced_porosity_attempted)
    return std::nullopt;

  auto reduced = solveReducedPorosity(point, context, reduced_porosity_attempted);
  if (!reduced)
    return std::nullopt;

  if (!reduced->activate_floor)
    reduced->point = verifyReducedConvergedPoint(*reduced, context);

  return reduced;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluateLocalPoint(
    const LocalCoordinates<M> & coordinates,
    const LocalSolveContext<M> & context,
    const std::array<bool, M> & floor_active)
{
  const auto & p = coordinates.p;
  const auto & q = coordinates.q;
  const auto & pore_porosity = coordinates.pore_porosity;
  const auto total_porosity = populationSum(pore_porosity);

  auto point = LocalPoint<M>{};
  point.p = p;
  point.q = q;
  point.pore_porosity = pore_porosity;
  point.floor_active = floor_active;
  point.inelastic_strain_increment.zero();

  const auto has_deviatoric_direction =
      context.trial_equiv_stress > this->_minimum_stress_magnitude;
  auto dev_direction = GenericRankTwoTensor<is_ad>();
  dev_direction.zero();
  if (has_deviatoric_direction)
    dev_direction = context.trial_dev_stress / context.trial_equiv_stress;
  const auto q_flow = has_deviatoric_direction ? q : GenericReal<is_ad>(0.0);

  if (total_porosity < 0.0)
    mooseException("In ", this->_name, ": local solve reached negative porosity.");
  // The hydrostatic closure and its pressure derivatives are evaluated at this local point.
  point.hydrostatic_stress = localHydrostaticStress(p, pore_porosity);
  const auto & hydrostatic_stress = point.hydrostatic_stress;
  validateHydrostaticStressState(hydrostatic_stress, "local coupled evaluation");

  if (this->gaugeStressScale(q_flow, hydrostatic_stress) > this->_maximum_stress_magnitude)
    mooseException("In ",
                   this->_name,
                   ": local solve exceeded maximum_stress_magnitude at p = ",
                   MetaPhysicL::raw_value(p),
                   ", q = ",
                   MetaPhysicL::raw_value(q_flow),
                   ", f = ",
                   MetaPhysicL::raw_value(total_porosity),
                   ".");

  const auto porosity_old = this->_porosity_old[this->_qp];
  const auto solid_fraction_old = 1.0 - porosity_old;
  if (solid_fraction_old <= 0.0)
    mooseException("In ", this->_name, ": invalid porosity factor in the local solve.");

  const auto elasticity_state =
      evaluatePorosityElasticity(context.elasticity_tensor, total_porosity);

  auto response = LpsCreepResponse<M>{};
  response.inelastic_strain_increment.zero();
  for (auto & derivative : response.dinelastic_dx)
    derivative.zero();

  if (this->hasViscoplasticDrive(q_flow, hydrostatic_stress, total_porosity))
    response = evaluateLpsCreepResponse(hydrostatic_stress, q_flow, dev_direction, pore_porosity);

  point.effective_inelastic_strain_increment = response.effective_inelastic_strain_increment;

  /*
   * Split the pore-volume part of the LPS flow while preserving the total-porosity
   * discretization exactly. In differential form, f_i = V_i/V gives
   *
   *   df_i = de_i - f_i de_v,       de_v = sum_i de_i.
   *
   * The scalar MOOSE update uses the fixed global-old solid fraction,
   *
   *   df = (1-f_old) de_v.
   *
   * Distribute the corresponding -f_old de_v correction among the pore populations in
   * proportion to their beginning-of-substep pore-volume shares. The population increments then
   * sum identically to the total-porosity update while reducing to the exact quotient kinematics
   * at the beginning of an unsubstepped update.
   */
  const auto pore_porosity_begin_total = populationSum(context.pore_porosity_begin);
  if (pore_porosity_begin_total <= 0.0)
    mooseException("In ", this->_name, ": porous local solve requires positive porosity.");

  PopulationState<M> dilution_coefficient{};
  for (const auto population_index : make_range(M))
    dilution_coefficient[population_index] =
        porosity_old * context.pore_porosity_begin[population_index] / pore_porosity_begin_total;

  const auto raw_total_volumetric_increment =
      populationSum(response.population_volumetric_strain_increment);
  PopulationState<M> raw_population_porosity_increment{};
  for (const auto population_index : make_range(M))
    raw_population_porosity_increment[population_index] =
        response.population_volumetric_strain_increment[population_index] -
        dilution_coefficient[population_index] * raw_total_volumetric_increment;
  point.raw_population_porosity_increment = raw_population_porosity_increment;

  /*
   * Population lower bounds constrain only the volumetric contribution needed to keep that pore
   * population admissible; the common deviatoric matrix creep remains active. Share the value
   * projection with the AD reconstruction, while retaining the analytical local-coordinate
   * derivatives here.
   */
  const auto projection =
      projectPopulationVolumetricIncrement(response.population_volumetric_strain_increment,
                                           context.pore_porosity_begin,
                                           context.porosity_floor,
                                           dilution_coefficient,
                                           floor_active);
  const auto & population_volumetric_increment = projection.population_volumetric_increment;
  auto dpopulation_volumetric_dx = response.dpopulation_volumetric_dx;

  // The active increments depend on the local unknowns only through S_F:
  // d eps_a = d_a / (1 - D_A) d S_F, which vanishes when every population is at its floor.
  if (anyFloorActive(floor_active))
  {
    std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>> dfree_increment_dx{};
    for (const auto population_index : make_range(M))
      if (!floor_active[population_index])
        for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
          dfree_increment_dx[x_index] += dpopulation_volumetric_dx[population_index][x_index];
    for (const auto population_index : make_range(M))
      if (floor_active[population_index])
        for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
          dpopulation_volumetric_dx[population_index][x_index] =
              dilution_coefficient[population_index] / projection.active_denominator *
              dfree_increment_dx[x_index];
  }

  const auto total_volumetric_increment = populationSum(population_volumetric_increment);
  std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>> dtotal_volumetric_dx{};
  for (const auto population_index : make_range(M))
    for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
      dtotal_volumetric_dx[x_index] += dpopulation_volumetric_dx[population_index][x_index];

  PopulationState<M> population_porosity_increment{};
  std::array<std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>>, M> dpopulation_porosity_dx{};
  for (const auto population_index : make_range(M))
  {
    population_porosity_increment[population_index] =
        population_volumetric_increment[population_index] -
        dilution_coefficient[population_index] * total_volumetric_increment;
    for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
      dpopulation_porosity_dx[population_index][x_index] =
          dpopulation_volumetric_dx[population_index][x_index] -
          dilution_coefficient[population_index] * dtotal_volumetric_dx[x_index];
  }

  point.inelastic_strain_increment = response.inelastic_strain_increment.deviatoric() +
                                     this->_identity_two * (total_volumetric_increment / 3.0);
  point.substep_control_inelastic_strain_increment =
      substepControlIncrement(response.effective_inelastic_strain_increment,
                              response.inelastic_strain_increment,
                              point.inelastic_strain_increment,
                              anyFloorActive(floor_active));

  std::array<GenericRankTwoTensor<is_ad>, LOCAL_SYSTEM_SIZE<M>> dinelastic_dx{};
  for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
    dinelastic_dx[x_index] = response.dinelastic_dx[x_index].deviatoric() +
                             this->_identity_two * (dtotal_volumetric_dx[x_index] / 3.0);

  const auto total_elastic_strain = context.elastic_strain_old +
                                    context.trial_elastic_strain_increment -
                                    point.inelastic_strain_increment;
  const auto stress_calculated = elasticity_state.tensor * total_elastic_strain;
  const auto p_calculated = stress_calculated.trace() / 3.0;
  const auto dev_stress_calculated = stress_calculated.deviatoric();
  const auto q_calculated = has_deviatoric_direction
                                ? 1.5 * dev_direction.doubleContraction(dev_stress_calculated)
                                : GenericReal<is_ad>(0.0);

  point.residual[P_INDEX] = p - p_calculated;
  point.residual[Q_INDEX] = has_deviatoric_direction ? q - q_calculated : q;
  for (const auto population_index : make_range(M))
  {
    const auto row = POROSITY_INDEX + population_index;
    point.residual[row] =
        floor_active[population_index]
            ? pore_porosity[population_index] - context.porosity_floor[population_index]
            : pore_porosity[population_index] - context.pore_porosity_begin[population_index] -
                  population_porosity_increment[population_index];
  }

  for (auto column = 0u; column < LOCAL_SYSTEM_SIZE<M>; ++column)
  {
    auto residual_stress_response = elasticity_state.tensor * dinelastic_dx[column];
    if (column >= POROSITY_INDEX)
      residual_stress_response -= elasticity_state.dporosity * total_elastic_strain;

    point.jacobian[P_INDEX][column] =
        (column == P_INDEX ? GenericReal<is_ad>(1.0) : GenericReal<is_ad>(0.0)) +
        residual_stress_response.trace() / 3.0;

    if (has_deviatoric_direction)
      point.jacobian[Q_INDEX][column] =
          (column == Q_INDEX ? GenericReal<is_ad>(1.0) : GenericReal<is_ad>(0.0)) +
          1.5 * dev_direction.doubleContraction(residual_stress_response.deviatoric());
    else
      point.jacobian[Q_INDEX][column] =
          column == Q_INDEX ? GenericReal<is_ad>(1.0) : GenericReal<is_ad>(0.0);

    for (const auto population_index : make_range(M))
    {
      const auto row = POROSITY_INDEX + population_index;
      if (floor_active[population_index])
        point.jacobian[row][column] =
            column == row ? GenericReal<is_ad>(1.0) : GenericReal<is_ad>(0.0);
      else
        point.jacobian[row][column] =
            (column == row ? GenericReal<is_ad>(1.0) : GenericReal<is_ad>(0.0)) -
            dpopulation_porosity_dx[population_index][column];
    }
  }

  return point;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::initializeLocalSolveScales(
    LocalSolveContext<M> & context) const
{
  using std::abs;
  using std::max;
  using std::min;

  /*
   * Do not use |p_eff| as the Newton conditioning scale for the matrix equilibrium equations. At
   * small porosity the additional hydrostatic driving pressure can greatly exceed p and q and
   * would make corrections unnecessarily small. Instead use matrix-elastic stress scales
   * associated with max_inelastic_increment; for an isotropic tensor,
   * K=(C1111+2 C1122)/3 and G=C1212. The separate physical convergence scale below intentionally
   * includes the active pore-pressure drive.
   */
  const auto total_porosity_begin = populationSum(context.pore_porosity_begin);
  const auto beginning_elasticity =
      evaluatePorosityElasticity(context.elasticity_tensor, total_porosity_begin).tensor;
  const auto bulk_modulus = abs(MetaPhysicL::raw_value(
      (beginning_elasticity(0, 0, 0, 0) + 2.0 * beginning_elasticity(0, 0, 1, 1)) / 3.0));
  const auto shear_modulus = abs(MetaPhysicL::raw_value(beginning_elasticity(0, 1, 0, 1)));
  context.p_scale = max({abs(MetaPhysicL::raw_value(context.p_trial)),
                         bulk_modulus * this->_max_inelastic_increment,
                         this->_minimum_stress_magnitude,
                         1.0});
  context.q_scale = max({abs(MetaPhysicL::raw_value(context.trial_equiv_stress)),
                         3.0 * shear_modulus * this->_max_inelastic_increment,
                         this->_minimum_stress_magnitude,
                         1.0});

  const auto trial_hydrostatic_stress =
      localHydrostaticStress(context.p_trial, context.pore_porosity_begin);
  validateHydrostaticStressState(trial_hydrostatic_stress, "physical convergence scaling");
  context.mechanical_convergence_scale =
      max(abs(MetaPhysicL::raw_value(context.p_trial)),
          MetaPhysicL::raw_value(
              gaugeStressScale(context.trial_equiv_stress, trial_hydrostatic_stress)));

  /*
   * Keep separate porosity scales for the Newton variable, line-search merit, and physical
   * convergence check. The variable scale may reflect a large admissible porosity change for good
   * conditioning, but using that same scale for the residual can make the line search effectively
   * blind to Rf when the accepted porosity is very small. Keep the merit scale within one decade of
   * the physical convergence scale while retaining the larger variable scale.
   */
  const auto characteristic_increment =
      max(0.0,
          (1.0 - MetaPhysicL::raw_value(this->_porosity_old[this->_qp])) *
              this->_max_inelastic_increment);
  for (const auto population_index : make_range(M))
  {
    const auto physical_scale =
        max({abs(MetaPhysicL::raw_value(context.pore_porosity_begin[population_index])),
             _local_porosity_scale_floor,
             MetaPhysicL::raw_value(context.porosity_floor[population_index]),
             10.0 * _porosity_bound_tolerance});
    context.porosity_convergence_scale[population_index] = physical_scale;
    context.porosity_variable_scale[population_index] =
        max(physical_scale, characteristic_increment);
    context.porosity_merit_scale[population_index] =
        max(physical_scale, min(characteristic_increment, 10.0 * physical_scale));
  }

  context.reduced_probe_tolerance = max(_local_newton_tolerance, 1.0e-5);
  // Reduced-root probing may be deliberately loose, but a recovered state must satisfy the same
  // final mechanical accuracy contract as an ordinary coupled Newton solve.
  context.reduced_final_tolerance = _local_newton_tolerance;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalResidual<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::scaledResidual(
    const LocalResidual<M> & residual, const LocalSolveContext<M> & context) const
{
  auto scaled = residual;
  scaled[P_INDEX] /= context.p_scale;
  scaled[Q_INDEX] /= context.q_scale;
  for (const auto population_index : make_range(M))
    scaled[POROSITY_INDEX + population_index] /= context.porosity_merit_scale[population_index];
  return scaled;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::convergenceResidualNorm(
    const LocalResidual<M> & residual,
    const LocalSolveContext<M> & context,
    const Real relative_tolerance) const
{
  const auto mechanical_norm =
      physicalMechanicalResidualNorm(residual,
                                     context.mechanical_convergence_scale,
                                     _local_newton_absolute_stress_tolerance,
                                     relative_tolerance);
  auto norm_squared = mechanical_norm * mechanical_norm;
  for (const auto population_index : make_range(M))
  {
    const auto porosity_residual =
        MetaPhysicL::raw_value(residual[POROSITY_INDEX + population_index]) /
        context.porosity_convergence_scale[population_index];
    if (!std::isfinite(porosity_residual))
      return std::numeric_limits<Real>::infinity();
    norm_squared += porosity_residual * porosity_residual;
  }

  return std::sqrt(norm_squared);
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
std::array<Real, PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LOCAL_SYSTEM_SIZE<M>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::localScales(const LocalSolveContext<M> & context,
                                                              const bool residual) const
{
  std::array<Real, LOCAL_SYSTEM_SIZE<M>> scale = {context.p_scale, context.q_scale};
  for (const auto population_index : make_range(M))
    scale[POROSITY_INDEX + population_index] =
        residual ? context.porosity_merit_scale[population_index]
                 : context.porosity_variable_scale[population_index];
  return scale;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template ScaledLocalJacobian<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::scaledJacobian(
    const LocalJacobian<M> & jacobian, const LocalSolveContext<M> & context) const
{
  const auto variable_scale = localScales(context, /*residual=*/false);
  const auto residual_scale = localScales(context, /*residual=*/true);
  auto scaled = ScaledLocalJacobian<M>{};
  for (auto row = 0u; row < LOCAL_SYSTEM_SIZE<M>; ++row)
    for (auto column = 0u; column < LOCAL_SYSTEM_SIZE<M>; ++column)
      scaled[row][column] = MetaPhysicL::raw_value(jacobian[row][column]) * variable_scale[column] /
                            residual_scale[row];
  return scaled;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::validateFiniteLocalPoint(
    const LocalPoint<M> & point, const char * stage) const
{
  validateFiniteValue(point.p, "local state", stage, "p");
  validateFiniteValue(point.q, "local state", stage, "q");
  for (const auto & porosity : point.pore_porosity)
    validateFiniteValue(porosity, "local state", stage, "pore population porosity");
  validateFiniteTensor(
      point.inelastic_strain_increment, "local state", stage, "inelastic strain increment");
  validateFiniteValue(point.effective_inelastic_strain_increment,
                      "local state",
                      stage,
                      "effective inelastic strain increment");
  validateFiniteValue(point.substep_control_inelastic_strain_increment,
                      "local state",
                      stage,
                      "substep control inelastic strain increment");
  for (const auto & value : point.residual)
    validateFiniteValue(value, "local state", stage, "residual");
  for (const auto & row : point.jacobian)
    for (const auto & value : row)
      validateFiniteValue(value, "local state", stage, "Jacobian");
  validateHydrostaticStressState(point.hydrostatic_stress, stage);
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::backtrackingLineSearch(
    const LocalPoint<M> & point,
    const LocalResidual<M> & correction_scaled,
    const Real initial_alpha,
    const LocalSolveContext<M> & context)
{
  // Trial evaluations are counted separately from accepted Newton iterations.
  auto alpha = initial_alpha;
  const auto current_scaled = scaledResidual(point.residual, context);
  auto current_norm_squared = Real(0.0);
  for (const auto & value : current_scaled)
  {
    const auto raw = MetaPhysicL::raw_value(value);
    current_norm_squared += raw * raw;
  }

  for (auto backtrack = 0u; backtrack <= _local_newton_max_backtracks; ++backtrack)
  {
    auto trial = point.coordinates();
    trial.p += alpha * context.p_scale * correction_scaled[P_INDEX];
    trial.q += alpha * context.q_scale * correction_scaled[Q_INDEX];
    auto populations_admissible = true;
    for (const auto population_index : make_range(M))
    {
      if (!point.floor_active[population_index])
        trial.pore_porosity[population_index] +=
            alpha * context.porosity_variable_scale[population_index] *
            correction_scaled[POROSITY_INDEX + population_index];
      else
        trial.pore_porosity[population_index] = point.pore_porosity[population_index];
      populations_admissible =
          populations_admissible &&
          std::isfinite(MetaPhysicL::raw_value(trial.pore_porosity[population_index])) &&
          trial.pore_porosity[population_index] >= context.porosity_floor[population_index];
    }

    const auto admissible = std::isfinite(MetaPhysicL::raw_value(trial.p)) &&
                            std::isfinite(MetaPhysicL::raw_value(trial.q)) && trial.q >= 0.0 &&
                            populations_admissible && populationSum(trial.pore_porosity) < 1.0;
    if (admissible)
      try
      {
        auto candidate = evaluateLocalPoint(trial, context, point.floor_active);
        const auto candidate_scaled = scaledResidual(candidate.residual, context);
        auto candidate_norm_squared = Real(0.0);
        for (const auto & value : candidate_scaled)
        {
          const auto raw = MetaPhysicL::raw_value(value);
          candidate_norm_squared += raw * raw;
        }
        if (candidate_norm_squared < current_norm_squared)
          return candidate;
      }
      catch (const MooseException &)
      {
      }

    alpha *= 0.5;
  }
  return std::nullopt;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
std::optional<typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveMechanicalAtFixedPorosity(
    const LocalCoordinates<M> & seed,
    const std::array<bool, M> & floor_active,
    const Real tolerance,
    const LocalSolveContext<M> & context)
{
  std::optional<LocalPoint<M>> point;
  try
  {
    point = evaluateLocalPoint(seed, context, floor_active);
  }
  catch (const MooseException &)
  {
    return std::nullopt;
  }

  constexpr auto max_iterations = 15u;
  for (auto iteration = 0u; iteration < max_iterations; ++iteration)
  {
    validateFiniteLocalPoint(*point, "fixed-porosity mechanical solve");

    if (physicalMechanicalResidualNorm(point->residual,
                                       context.mechanical_convergence_scale,
                                       _local_newton_absolute_stress_tolerance,
                                       tolerance) <= tolerance)
      return point;

    const auto residual = scaledResidual(point->residual, context);
    const auto local_jacobian = scaledJacobian(point->jacobian, context);
    const auto mechanical_jacobian = FixedMatrix<Real, 2>{
        {{local_jacobian[P_INDEX][P_INDEX], local_jacobian[P_INDEX][Q_INDEX]},
         {local_jacobian[Q_INDEX][P_INDEX], local_jacobian[Q_INDEX][Q_INDEX]}}};
    const auto mechanical_rhs =
        FixedVector<GenericReal<is_ad>, 2>{-residual[P_INDEX], -residual[Q_INDEX]};
    auto mechanical_correction = FixedVector<GenericReal<is_ad>, 2>{};

    if (!solveLinearSystem(mechanical_jacobian, mechanical_rhs, mechanical_correction))
      return std::nullopt;

    const auto residual_p = MetaPhysicL::raw_value(residual[P_INDEX]);
    const auto residual_q = MetaPhysicL::raw_value(residual[Q_INDEX]);
    const auto current_mechanical_norm_squared = residual_p * residual_p + residual_q * residual_q;
    auto alpha = _local_newton_relaxation;
    auto accepted_candidate = std::optional<LocalPoint<M>>{};

    for (auto backtrack = 0u; backtrack <= _local_newton_max_backtracks; ++backtrack)
    {
      auto trial = point->coordinates();
      trial.p += alpha * context.p_scale * mechanical_correction[0];
      trial.q += alpha * context.q_scale * mechanical_correction[1];

      const auto p_raw = MetaPhysicL::raw_value(trial.p);
      const auto q_raw = MetaPhysicL::raw_value(trial.q);
      if (std::isfinite(p_raw) && std::isfinite(q_raw) && trial.q >= 0.0)
        try
        {
          auto candidate = evaluateLocalPoint(trial, context, point->floor_active);
          const auto candidate_residual = scaledResidual(candidate.residual, context);
          const auto candidate_residual_p = MetaPhysicL::raw_value(candidate_residual[P_INDEX]);
          const auto candidate_residual_q = MetaPhysicL::raw_value(candidate_residual[Q_INDEX]);
          const auto candidate_mechanical_norm_squared =
              candidate_residual_p * candidate_residual_p +
              candidate_residual_q * candidate_residual_q;
          if (candidate_mechanical_norm_squared < current_mechanical_norm_squared)
          {
            accepted_candidate = candidate;
            break;
          }
        }
        catch (const MooseException &)
        {
        }

      alpha *= 0.5;
    }

    if (!accepted_candidate)
      return std::nullopt;

    point = accepted_candidate;
  }

  return physicalMechanicalResidualNorm(point->residual,
                                        context.mechanical_convergence_scale,
                                        _local_newton_absolute_stress_tolerance,
                                        tolerance) <= tolerance
             ? point
             : std::nullopt;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solveCoupledNewton(
    LocalPoint<M> point,
    const LocalSolveContext<M> & context,
    std::array<bool, M> & activate_floor,
    bool & reduced_porosity_attempted)
{
  activate_floor.fill(false);
  // Total porosity implied by the unconstrained population increments at one Newton state.
  const auto implied_total_porosity = [&context](const LocalPoint<M> & state)
  {
    return populationSum(context.pore_porosity_begin) +
           populationSum(state.raw_population_porosity_increment);
  };
  const auto total_floor_reached = [this, &implied_total_porosity](const LocalPoint<M> & state)
  { return implied_total_porosity(state) <= _minimum_porosity + _porosity_bound_tolerance; };
  // Activate every free population once the unconstrained total porosity reaches
  // minimum_porosity, and otherwise each free population whose unconstrained increment reaches
  // its own floor. Returns whether any floor was newly activated.
  const auto activate_reached_floors =
      [this, &context, &activate_floor, &total_floor_reached](const LocalPoint<M> & state)
  {
    const auto total_reached = total_floor_reached(state);
    for (const auto population_index : make_range(M))
      if (!state.floor_active[population_index] &&
          (total_reached ||
           context.pore_porosity_begin[population_index] +
                   state.raw_population_porosity_increment[population_index] <=
               context.porosity_floor[population_index] + _porosity_bound_tolerance))
        activate_floor[population_index] = true;
    return anyFloorActive(activate_floor);
  };
  // Return a converged or floor-reaching one-population reduced-porosity recovery, if any.
  const auto try_reduced_recovery = [&]() -> std::optional<LocalPoint<M>>
  {
    if constexpr (M == 1)
      if (const auto recovered =
              tryReducedPorosityRecovery(point, context, reduced_porosity_attempted))
      {
        activate_floor[0] = recovered->activate_floor;
        return recovered->point;
      }
    return std::nullopt;
  };
  const auto stagnation_converged = [this, &context](const LocalPoint<M> & state)
  {
    const auto converged =
        convergenceResidualNorm(state.residual, context, _local_newton_stagnation_tolerance) <=
        _local_newton_stagnation_tolerance;
    if (converged && this->_verbose)
      Moose::out << "In " << this->_name << ": local solve accepted at the stagnation tolerance."
                 << std::endl;
    return converged;
  };

  for (auto iteration = 0u; iteration < _local_newton_max_iterations; ++iteration)
  {
    validateFiniteLocalPoint(point, "coupled Newton iteration");
    const auto residual_norm =
        convergenceResidualNorm(point.residual, context, _local_newton_tolerance);
    if (residual_norm <= _local_newton_tolerance)
      return point;
    const auto jacobian = scaledJacobian(point.jacobian, context);
    const auto residual = scaledResidual(point.residual, context);
    LocalResidual<M> rhs{};
    for (const auto row : make_range(LOCAL_SYSTEM_SIZE<M>))
      rhs[row] = -residual[row];
    auto correction = LocalResidual<M>{};
    if (!solveLinearSystem(jacobian, rhs, correction))
      mooseException("In ", this->_name, ": singular analytical local (p,q,f_k) Jacobian.");

    if (populationSum(point.pore_porosity) <=
            _minimum_porosity + 10.0 * _porosity_bound_tolerance &&
        total_floor_reached(point) && activate_reached_floors(point))
      return point;

    auto alpha = _local_newton_relaxation;
    for (const auto population_index : make_range(M))
    {
      if (point.floor_active[population_index])
        continue;
      const auto column = POROSITY_INDEX + population_index;
      const auto delta = context.porosity_variable_scale[population_index] *
                         MetaPhysicL::raw_value(correction[column]);
      const auto floor_value = MetaPhysicL::raw_value(context.porosity_floor[population_index]);
      const auto distance =
          MetaPhysicL::raw_value(point.pore_porosity[population_index]) - floor_value;
      const auto implied = context.pore_porosity_begin[population_index] +
                           point.raw_population_porosity_increment[population_index];
      if (delta < 0.0 && distance <= 10.0 * _porosity_bound_tolerance &&
          implied <= floor_value + _porosity_bound_tolerance)
      {
        activate_floor[population_index] = true;
        return point;
      }
      if (delta < 0.0 && distance > 0.0)
        alpha = std::min(alpha, 0.99 * distance / (-delta));
    }

    const auto candidate = backtrackingLineSearch(point, correction, alpha, context);
    if (candidate)
    {
      point = *candidate;
      continue;
    }

    /*
     * Reduced-porosity globalization is intentionally deferred while the MOOSE adaptive substepper
     * can still reduce the constitutive timestep. The reduced solve can require many additional
     * p-q equilibrations and porosity probes; paying that cost on a coarse local attempt is wasted
     * if the parent driver can simply retry with a finer subdivision. At the finest allowed
     * subdivision retain the full reduced-porosity rescue before requesting a global timestep cut.
     */
    const auto adaptive_refinement_available = adaptiveSubstepRefinementAvailable();
    if (!adaptive_refinement_available && !reduced_porosity_attempted)
    {
      if (const auto recovered = try_reduced_recovery())
        return *recovered;
      if (this->_verbose && reduced_porosity_attempted)
        Moose::out << "Reduced porosity search did not find a converged free root." << std::endl;
    }

    // Activate a physical floor only when the free increment itself reaches the bound.
    if (activate_reached_floors(point) || stagnation_converged(point))
      return point;

    if (adaptive_refinement_available)
    {
      if (this->_verbose)
        Moose::out << "In " << this->_name
                   << ": deferring reduced-porosity recovery to finer adaptive substeps."
                   << std::endl;
      mooseException("In ",
                     this->_name,
                     ": coupled local line search failed while finer adaptive constitutive "
                     "substeps remain available.");
    }

    mooseException("In ",
                   this->_name,
                   ": analytical coupled local (p,q,f_k) Newton line search failed on timestep ",
                   this->_t_step,
                   ". Ordinary convergence residual norm = ",
                   residual_norm,
                   ", mechanical residual magnitude [Pa] = ",
                   physicalMechanicalResidualMagnitude(point.residual),
                   ", total porosity = ",
                   MetaPhysicL::raw_value(populationSum(point.pore_porosity)),
                   ", reduced fallback used = ",
                   reduced_porosity_attempted,
                   ".");
  }

  /*
   * After the iteration limit, activate a floor only if mechanics are already reasonably
   * equilibrated and the current constitutive increment reaches the bound.
   */
  const auto mechanical_residual_norm =
      physicalMechanicalResidualNorm(point.residual,
                                     context.mechanical_convergence_scale,
                                     _local_newton_absolute_stress_tolerance,
                                     context.reduced_probe_tolerance);
  if (mechanical_residual_norm <= context.reduced_probe_tolerance && activate_reached_floors(point))
    return point;

  if (stagnation_converged(point))
    return point;

  /*
   * A coupled Newton solve can exhaust its iteration budget while continuing to accept line-search
   * steps, so the failed-line-search recovery path is never reached. Prefer a cheaper adaptive
   * constitutive refinement while one remains available; only the finest allowed subdivision pays
   * for the reduced-porosity globalization before requesting a global timestep cut.
   */
  if (adaptiveSubstepRefinementAvailable())
  {
    if (this->_verbose)
      Moose::out << "In " << this->_name
                 << ": deferring reduced-porosity recovery after the coupled Newton iteration "
                    "limit to finer adaptive substeps."
                 << std::endl;
    mooseException("In ",
                   this->_name,
                   ": coupled local Newton reached its iteration limit while finer adaptive "
                   "constitutive substeps remain available.");
  }

  if (!anyFloorActive(point.floor_active) && !reduced_porosity_attempted)
  {
    if (this->_verbose)
      Moose::out << "Reduced porosity recovery after coupled Newton iteration limit." << std::endl;
    if (const auto recovered = try_reduced_recovery())
      return *recovered;
  }

  /*
   * At the finest permitted subdivision, the coupled Newton can stall after the porosity equations
   * are already effectively converged while a small p-q imbalance remains. Project the current
   * state onto the fixed-porosity mechanical equilibrium manifold before requesting an expensive
   * global timestep cut. The recovery is accepted only if the complete physical convergence
   * criterion is satisfied afterward.
   */
  auto residual_norm =
      convergenceResidualNorm(point.residual, context, _local_newton_stagnation_tolerance);
  if (const auto polished = solveMechanicalAtFixedPorosity(
          point.coordinates(), point.floor_active, _local_newton_stagnation_tolerance, context))
  {
    if (stagnation_converged(*polished))
    {
      if (this->_verbose)
        Moose::out << "In " << this->_name
                   << ": fixed-porosity mechanical recovery converged at the finest "
                      "constitutive subdivision."
                   << std::endl;
      return *polished;
    }

    point = *polished;
    residual_norm =
        convergenceResidualNorm(point.residual, context, _local_newton_stagnation_tolerance);
  }

  mooseException("In ",
                 this->_name,
                 ": analytical local (p,q,f_k) Newton failed to converge in ",
                 _local_newton_max_iterations,
                 " iterations. Final stagnation-scaled residual norm = ",
                 residual_norm,
                 ", mechanical residual magnitude [Pa] = ",
                 physicalMechanicalResidualMagnitude(point.residual),
                 ", stagnation mechanical residual limit [Pa] = ",
                 physicalMechanicalResidualLimit(context.mechanical_convergence_scale,
                                                 _local_newton_absolute_stress_tolerance,
                                                 _local_newton_stagnation_tolerance),
                 ", reduced fallback used = ",
                 reduced_porosity_attempted,
                 ".");
  return point; // Unreachable after mooseException.
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::solvePorosityActiveSet(
    const LocalSolveContext<M> & context)
{
  std::array<bool, M> floor_active{};
  auto coordinates =
      LocalCoordinates<M>{context.p_trial, context.trial_equiv_stress, context.pore_porosity_begin};
  for (const auto population_index : make_range(M))
    if (context.pore_porosity_begin[population_index] <=
        context.porosity_floor[population_index] + _porosity_bound_tolerance)
    {
      floor_active[population_index] = true;
      coordinates.pore_porosity[population_index] = context.porosity_floor[population_index];
    }

  auto point = evaluateLocalPoint(coordinates, context, floor_active);
  // The reduced-porosity recovery is attempted at most once per local solve.
  auto reduced_porosity_attempted = false;
  // Each population can be activated and released once, plus the initial and final solves.
  constexpr auto max_active_set_iterations = 2u * M + 2u;
  for (auto active_set_iteration = 0u; active_set_iteration < max_active_set_iterations;
       ++active_set_iteration)
  {
    std::array<bool, M> activate_floor{};
    point = solveCoupledNewton(point, context, activate_floor, reduced_porosity_attempted);

    if (anyFloorActive(activate_floor))
    {
      for (const auto population_index : make_range(M))
        if (activate_floor[population_index])
          floor_active[population_index] = true;

      for (const auto population_index : make_range(M))
        if (floor_active[population_index])
          point.pore_porosity[population_index] = context.porosity_floor[population_index];

      point = evaluateLocalPoint(point.coordinates(), context, floor_active);
      continue;
    }

    /*
     * Check complementarity for every active population. Evaluate the unconstrained population
     * residual at the converged floor state while retaining any other active population. With
     * R_fi = f_i - f_i,implied, a negative free residual means that the unconstrained state wants
     * f_i above its floor and the bound must be released.
     */
    auto release_floor = floor_active;
    auto any_release = false;
    for (const auto population_index : make_range(M))
      if (floor_active[population_index])
      {
        auto trial_floor_active = floor_active;
        trial_floor_active[population_index] = false;
        const auto free_point =
            evaluateLocalPoint(point.coordinates(), context, trial_floor_active);
        const auto row = POROSITY_INDEX + population_index;
        if (free_point.residual[row] < -_porosity_bound_tolerance)
        {
          release_floor[population_index] = false;
          any_release = true;
          if (this->_verbose)
            Moose::out << "Porosity active set: releasing population " << population_index
                       << " floor at active_set_iteration = " << active_set_iteration
                       << ", free residual = " << MetaPhysicL::raw_value(free_point.residual[row])
                       << std::endl;
        }
      }

    if (!any_release)
      return point;

    floor_active = release_floor;
    point = evaluateLocalPoint(point.coordinates(), context, floor_active);
  }

  mooseException(
      "In ", this->_name, ": pore-population lower-bound active set failed to stabilize.");
  return point; // Unreachable after mooseException.
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LocalPoint<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::reconstructImplicitSensitivity(
    const LocalPoint<M> & point, const LocalSolveContext<M> & context)
{
  if constexpr (!is_ad)
    return point;
  else
  {
    validateFiniteLocalPoint(point, "implicit AD reconstruction");
    const auto jacobian = scaledJacobian(point.jacobian, context);
    const auto residual = scaledResidual(point.residual, context);
    LocalResidual<M> rhs{};
    for (auto row = 0u; row < LOCAL_SYSTEM_SIZE<M>; ++row)
      rhs[row] = -residual[row];
    auto correction = LocalResidual<M>{};
    if (!solveLinearSystem(jacobian, rhs, correction))
      mooseException(
          "In ", this->_name, ": singular local Jacobian during AD sensitivity reconstruction.");

    auto coordinates = point.coordinates();
    const auto variable_scale = localScales(context, /*residual=*/false);
    auto delta = LocalResidual<M>{};
    for (const auto x_index : make_range(LOCAL_SYSTEM_SIZE<M>))
      delta[x_index] = variable_scale[x_index] * correction[x_index];
    coordinates.p += delta[P_INDEX] - MetaPhysicL::raw_value(delta[P_INDEX]);
    coordinates.q += delta[Q_INDEX] - MetaPhysicL::raw_value(delta[Q_INDEX]);
    for (const auto population_index : make_range(M))
      if (!point.floor_active[population_index])
        coordinates.pore_porosity[population_index] +=
            delta[POROSITY_INDEX + population_index] -
            MetaPhysicL::raw_value(delta[POROSITY_INDEX + population_index]);

    /*
     * Raw p, q, and pore porosities are already converged. Only their derivative payload changed.
     * Re-evaluating evaluateLocalPoint() here would rebuild the full local residual,
     * Jacobian, and second-derivative LPS response even though none are used after sensitivity
     * reconstruction. Recompute only the accepted hydrostatic closure and creep-flow values needed
     * by commitLocalPoint(); AD propagates the corrected coordinate sensitivities
     * through this value-only path.
     */
    auto reconstructed = point;
    reconstructed.p = coordinates.p;
    reconstructed.q = coordinates.q;
    reconstructed.pore_porosity = coordinates.pore_porosity;

    const auto total_porosity = populationSum(coordinates.pore_porosity);
    reconstructed.hydrostatic_stress =
        localHydrostaticStress(coordinates.p, coordinates.pore_porosity);
    validateHydrostaticStressState(reconstructed.hydrostatic_stress, "implicit AD reconstruction");

    const auto has_deviatoric_direction =
        context.trial_equiv_stress > this->_minimum_stress_magnitude;
    auto dev_direction = GenericRankTwoTensor<is_ad>();
    dev_direction.zero();
    if (has_deviatoric_direction)
      dev_direction = context.trial_dev_stress / context.trial_equiv_stress;
    const auto q_flow = has_deviatoric_direction ? coordinates.q : GenericReal<is_ad>(0.0);

    auto response = LpsCreepResponse<M>{};
    response.inelastic_strain_increment.zero();
    if (this->hasViscoplasticDrive(q_flow, reconstructed.hydrostatic_stress, total_porosity))
      response = evaluateLpsCreepResponse(reconstructed.hydrostatic_stress,
                                          q_flow,
                                          dev_direction,
                                          coordinates.pore_porosity,
                                          /*derivatives=*/false);
    reconstructed.effective_inelastic_strain_increment =
        response.effective_inelastic_strain_increment;

    const auto porosity_old = this->_porosity_old[this->_qp];
    const auto solid_fraction_old = 1.0 - porosity_old;
    const auto pore_porosity_begin_total = populationSum(context.pore_porosity_begin);
    if (solid_fraction_old <= 0.0 || pore_porosity_begin_total <= 0.0)
      mooseException(
          "In ", this->_name, ": invalid porosity state during AD sensitivity reconstruction.");

    PopulationState<M> dilution_coefficient{};
    for (const auto population_index : make_range(M))
      dilution_coefficient[population_index] =
          porosity_old * context.pore_porosity_begin[population_index] / pore_porosity_begin_total;

    const auto projection =
        projectPopulationVolumetricIncrement(response.population_volumetric_strain_increment,
                                             context.pore_porosity_begin,
                                             context.porosity_floor,
                                             dilution_coefficient,
                                             point.floor_active);
    const auto total_volumetric_increment =
        populationSum(projection.population_volumetric_increment);
    reconstructed.inelastic_strain_increment =
        response.inelastic_strain_increment.deviatoric() +
        this->_identity_two * (total_volumetric_increment / 3.0);
    reconstructed.substep_control_inelastic_strain_increment =
        substepControlIncrement(response.effective_inelastic_strain_increment,
                                response.inelastic_strain_increment,
                                reconstructed.inelastic_strain_increment,
                                anyFloorActive(point.floor_active));

    validateFiniteLocalPoint(reconstructed, "implicit AD reconstruction");
    return reconstructed;
  }
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
RankFourTensor
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeConsistentTangent(
    const LocalPoint<M> & point,
    const LocalSolveContext<M> & context,
    ScalarSubstepSensitivity * const substep_sensitivity) const
{
  if (substep_sensitivity)
  {
    *substep_sensitivity = ScalarSubstepSensitivity{};
    substep_sensitivity->porosity_trial_strain.zero();
    substep_sensitivity->stress_porosity_begin.zero();
  }

  /*
   * The converged local coordinates x=(p,q,f_k) satisfy R(x,p_trial,q_trial)=0. With
   * porosity-dependent isotropic elasticity, the current local K(f) and G(f) can differ from the
   * beginning-of-substep moduli used to define p_trial and q_trial. The mechanical right-hand
   * sides therefore carry K(f)/K_begin and G(f)/G_begin. The elasticity correction depends on total
   * porosity f=sum_k f_k, so every porosity column of the local Jacobian already contains the same
   * explicit dC/df term, and these solves recover the full implicit porosity-elasticity coupling.
   * Reconstruct d sigma/d epsilon from sigma = p I + q n on the active deviatoric branch.
   */
  validateFiniteLocalPoint(point, "consistent tangent evaluation");

  const auto beginning_total_porosity = populationSum(context.pore_porosity_begin);
  const auto current_total_porosity = populationSum(point.pore_porosity);
  const auto beginning_elasticity_state =
      evaluatePorosityElasticity(context.elasticity_tensor, beginning_total_porosity);
  const auto current_elasticity_state =
      evaluatePorosityElasticity(context.elasticity_tensor, current_total_porosity);
  const auto beginning_bulk =
      MetaPhysicL::raw_value((beginning_elasticity_state.tensor(0, 0, 0, 0) +
                              2.0 * beginning_elasticity_state.tensor(0, 0, 1, 1)) /
                             3.0);
  const auto current_bulk =
      MetaPhysicL::raw_value((current_elasticity_state.tensor(0, 0, 0, 0) +
                              2.0 * current_elasticity_state.tensor(0, 0, 1, 1)) /
                             3.0);
  const auto beginning_shear =
      MetaPhysicL::raw_value(beginning_elasticity_state.tensor(0, 1, 0, 1));
  const auto current_shear = MetaPhysicL::raw_value(current_elasticity_state.tensor(0, 1, 0, 1));

  const auto jacobian = scaledJacobian(point.jacobian, context);
  const auto variable_scale = localScales(context, /*residual=*/false);
  const auto residual_scale = localScales(context, /*residual=*/true);

  const auto solve_trial_sensitivity =
      [&](const unsigned int trial_component, const Real mechanical_rhs)
  {
    FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> rhs{};
    rhs[trial_component] = mechanical_rhs / residual_scale[trial_component];
    FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> scaled_sensitivity{};
    if (!solveLinearSystem(jacobian, rhs, scaled_sensitivity))
      mooseException("In ",
                     this->_name,
                     ": singular analytical local (p,q,f_k) Jacobian during consistent tangent "
                     "evaluation.");
    FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> sensitivity{};
    for (auto i = 0u; i < LOCAL_SYSTEM_SIZE<M>; ++i)
      sensitivity[i] = variable_scale[i] * scaled_sensitivity[i];
    return sensitivity;
  };

  const auto sensitivity_p_trial = solve_trial_sensitivity(P_INDEX, current_bulk / beginning_bulk);
  const auto q_trial = MetaPhysicL::raw_value(context.trial_equiv_stress);
  const auto has_deviatoric_direction = q_trial > this->_minimum_stress_magnitude;
  FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> sensitivity_q_trial{};
  if (has_deviatoric_direction)
    sensitivity_q_trial = solve_trial_sensitivity(Q_INDEX, current_shear / beginning_shear);

  const auto elasticity =
      [&](const unsigned int i, const unsigned int j, const unsigned int k, const unsigned int l)
  { return MetaPhysicL::raw_value(beginning_elasticity_state.tensor(i, j, k, l)); };
  const auto identity = RankTwoTensor(RankTwoTensor::initIdentity);
  auto hydro_trial_gradient = RankTwoTensor();
  auto equiv_trial_gradient = RankTwoTensor();
  auto dev_direction = RankTwoTensor();
  hydro_trial_gradient.zero();
  equiv_trial_gradient.zero();
  dev_direction.zero();

  if (has_deviatoric_direction)
    for (auto i = 0u; i < 3; ++i)
      for (auto j = 0u; j < 3; ++j)
        dev_direction(i, j) = MetaPhysicL::raw_value(context.trial_dev_stress(i, j)) / q_trial;

  for (auto k = 0u; k < 3; ++k)
    for (auto l = 0u; l < 3; ++l)
    {
      for (auto i = 0u; i < 3; ++i)
        hydro_trial_gradient(k, l) += elasticity(i, i, k, l) / 3.0;
      if (has_deviatoric_direction)
        for (auto i = 0u; i < 3; ++i)
          for (auto j = 0u; j < 3; ++j)
            equiv_trial_gradient(k, l) += 1.5 * dev_direction(i, j) * elasticity(i, j, k, l);
    }

  auto tangent = RankFourTensor();
  tangent.zero();
  if (!has_deviatoric_direction)
  {
    const auto dp_dp_trial = sensitivity_p_trial[P_INDEX];
    auto df_dp_trial = Real(0.0);
    for (const auto population_index : make_range(M))
      df_dp_trial += sensitivity_p_trial[POROSITY_INDEX + population_index];
    const auto total_elastic_strain = context.elastic_strain_old +
                                      context.trial_elastic_strain_increment -
                                      point.inelastic_strain_increment;
    const auto dporosity_stress = current_elasticity_state.dporosity * total_elastic_strain;
    const auto dporosity_stress_hydro = MetaPhysicL::raw_value(dporosity_stress.trace() / 3.0);

    for (auto i = 0u; i < 3; ++i)
      for (auto j = 0u; j < 3; ++j)
        for (auto k = 0u; k < 3; ++k)
          for (auto l = 0u; l < 3; ++l)
          {
            auto current_hydro_gradient = Real(0.0);
            for (auto m = 0u; m < 3; ++m)
              current_hydro_gradient +=
                  MetaPhysicL::raw_value(current_elasticity_state.tensor(m, m, k, l)) / 3.0;

            const auto current_deviatoric_gradient =
                MetaPhysicL::raw_value(current_elasticity_state.tensor(i, j, k, l)) -
                identity(i, j) * current_hydro_gradient;
            const auto dporosity_deviatoric_stress =
                MetaPhysicL::raw_value(dporosity_stress(i, j)) -
                identity(i, j) * dporosity_stress_hydro;
            const auto f_gradient = df_dp_trial * hydro_trial_gradient(k, l);

            tangent(i, j, k, l) = identity(i, j) * dp_dp_trial * hydro_trial_gradient(k, l) +
                                  current_deviatoric_gradient +
                                  dporosity_deviatoric_stress * f_gradient;
          }
  }
  else
  {
    const auto dp_dp_trial = sensitivity_p_trial[P_INDEX];
    const auto dq_dp_trial = sensitivity_p_trial[Q_INDEX];
    const auto dp_dq_trial = sensitivity_q_trial[P_INDEX];
    const auto dq_dq_trial = sensitivity_q_trial[Q_INDEX];
    const auto q = MetaPhysicL::raw_value(point.q);
    auto p_gradient = RankTwoTensor();
    auto q_gradient = RankTwoTensor();
    p_gradient.zero();
    q_gradient.zero();
    for (auto k = 0u; k < 3; ++k)
      for (auto l = 0u; l < 3; ++l)
      {
        p_gradient(k, l) =
            dp_dp_trial * hydro_trial_gradient(k, l) + dp_dq_trial * equiv_trial_gradient(k, l);
        q_gradient(k, l) =
            dq_dp_trial * hydro_trial_gradient(k, l) + dq_dq_trial * equiv_trial_gradient(k, l);
      }
    for (auto i = 0u; i < 3; ++i)
      for (auto j = 0u; j < 3; ++j)
        for (auto k = 0u; k < 3; ++k)
          for (auto l = 0u; l < 3; ++l)
          {
            const auto dev_trial_gradient =
                elasticity(i, j, k, l) - identity(i, j) * hydro_trial_gradient(k, l);
            const auto dev_direction_gradient =
                (dev_trial_gradient - dev_direction(i, j) * equiv_trial_gradient(k, l)) / q_trial;
            tangent(i, j, k, l) = identity(i, j) * p_gradient(k, l) +
                                  dev_direction(i, j) * q_gradient(k, l) +
                                  q * dev_direction_gradient;
          }
  }

  for (auto i = 0u; i < 3; ++i)
    for (auto j = 0u; j < 3; ++j)
      for (auto k = 0u; k < 3; ++k)
        for (auto l = 0u; l < 3; ++l)
          if (!std::isfinite(tangent(i, j, k, l)))
            mooseException("In ",
                           this->_name,
                           ": nonfinite consistent tangent component (",
                           i,
                           ",",
                           j,
                           ",",
                           k,
                           ",",
                           l,
                           ") = ",
                           tangent(i, j, k, l),
                           ".");

  if constexpr (M == 1)
    if (substep_sensitivity && !point.floor_active[0] && !porosityDependentElasticityEnabled() &&
        MetaPhysicL::raw_value(context.pore_porosity_begin[0]) >
            MetaPhysicL::raw_value(context.porosity_floor[0]) + _porosity_bound_tolerance)
    {
      for (auto k = 0u; k < 3; ++k)
        for (auto l = 0u; l < 3; ++l)
          substep_sensitivity->porosity_trial_strain(k, l) =
              sensitivity_p_trial[POROSITY_INDEX] * hydro_trial_gradient(k, l) +
              sensitivity_q_trial[POROSITY_INDEX] * equiv_trial_gradient(k, l);

      // R_f contains -f_begin on the smooth free-porosity branch, hence J dx/df_begin = e_f.
      FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> rhs{};
      rhs[POROSITY_INDEX] = 1.0 / residual_scale[POROSITY_INDEX];
      FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> scaled_sensitivity{};
      if (solveLinearSystem(jacobian, rhs, scaled_sensitivity))
      {
        FixedVector<Real, LOCAL_SYSTEM_SIZE<M>> sensitivity_f_begin{};
        for (const auto i : make_range(LOCAL_SYSTEM_SIZE<M>))
          sensitivity_f_begin[i] = variable_scale[i] * scaled_sensitivity[i];

        for (auto i = 0u; i < 3; ++i)
          for (auto j = 0u; j < 3; ++j)
            substep_sensitivity->stress_porosity_begin(i, j) =
                identity(i, j) * sensitivity_f_begin[P_INDEX] +
                dev_direction(i, j) * sensitivity_f_begin[Q_INDEX];
        substep_sensitivity->porosity_porosity_begin = sensitivity_f_begin[POROSITY_INDEX];

        auto finite = std::isfinite(substep_sensitivity->porosity_porosity_begin);
        for (auto i = 0u; i < 3; ++i)
          for (auto j = 0u; j < 3; ++j)
            finite = finite && std::isfinite(substep_sensitivity->porosity_trial_strain(i, j)) &&
                     std::isfinite(substep_sensitivity->stress_porosity_begin(i, j));
        substep_sensitivity->valid = finite;
      }
    }

  return tangent;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::commitLocalPoint(
    const LocalPoint<M> & point,
    const LocalSolveContext<M> & context,
    GenericRankTwoTensor<is_ad> & elastic_strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress,
    GenericReal<is_ad> & effective_inelastic_strain_increment)
{
  validateFiniteLocalPoint(point, "local state commit");
  inelastic_strain_increment = point.inelastic_strain_increment;
  elastic_strain_increment = context.trial_elastic_strain_increment - inelastic_strain_increment;
  const auto total_porosity = populationSum(point.pore_porosity);
  const auto candidate_elasticity =
      evaluatePorosityElasticity(context.elasticity_tensor, total_porosity);
  stress = candidate_elasticity.tensor * (context.elastic_strain_old + elastic_strain_increment);
  validateFiniteTensor(stress, "committed constitutive state", "local state commit", "stress");
  effective_inelastic_strain_increment = point.effective_inelastic_strain_increment;
  _substep_control_inelastic_strain_increment = point.substep_control_inelastic_strain_increment;

  const auto q_flow = context.trial_equiv_stress > this->_minimum_stress_magnitude
                          ? point.q
                          : GenericReal<is_ad>(0.0);
  this->setGaugeStresses(q_flow, point.hydrostatic_stress, total_porosity);
  this->_hydro_stress = point.p;

  // Accept roundoff-level undershoot of a porosity floor at the floor itself.
  auto accepted_porosity = point.pore_porosity;
  for (const auto population_index : make_range(M))
  {
    const auto & floor = context.porosity_floor[population_index];
    if (accepted_porosity[population_index] < floor)
    {
      if (floor - accepted_porosity[population_index] > _porosity_bound_tolerance)
        mooseException("In ",
                       this->_name,
                       ": converged porosity of pore population ",
                       population_index,
                       " is below its floor. porosity = ",
                       MetaPhysicL::raw_value(accepted_porosity[population_index]),
                       ", floor = ",
                       MetaPhysicL::raw_value(floor),
                       ".");
      accepted_porosity[population_index] = floor;
    }
  }
  this->_intermediate_porosity = populationSum(accepted_porosity);
  localPorosityStateAccepted(inelastic_strain_increment, accepted_porosity);
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::updateStateOneStepLocal(
    GenericRankTwoTensor<is_ad> & elastic_strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const GenericRankTwoTensor<is_ad> & elastic_strain_old,
    GenericReal<is_ad> & effective_inelastic_strain_increment)
{
  const auto trial_elastic_strain_increment = elastic_strain_increment;
  const auto total_porosity_begin = boundedBeginningPorosity();
  const auto beginning_elasticity =
      evaluatePorosityElasticity(elasticity_tensor, total_porosity_begin).tensor;
  auto trial_stress = stress;
  if (porosityDependentElasticityEnabled())
    trial_stress = beginning_elasticity * (elastic_strain_old + trial_elastic_strain_increment);
  const auto p_trial = trial_stress.trace() / 3.0;
  const auto trial_dev_stress = trial_stress.deviatoric();
  const auto q_trial = this->equivalentStress(trial_dev_stress);

  // Allow the derived model to prepare any state needed by the local constitutive solve.
  this->computeStressInitialize(q_trial, beginning_elasticity);

  auto context = LocalSolveContext<M>{p_trial,
                                      trial_dev_stress,
                                      q_trial,
                                      {},
                                      {},
                                      trial_elastic_strain_increment,
                                      elastic_strain_old,
                                      elasticity_tensor};
  if constexpr (M == 1)
  {
    context.pore_porosity_begin[0] = total_porosity_begin;
    context.porosity_floor[0] = scalarPorosityFloor();
  }
  else
  {
    context.pore_porosity_begin = porePorosityState(total_porosity_begin);
    const auto population_sum = populationSum(context.pore_porosity_begin);
    const auto population_sum_raw = MetaPhysicL::raw_value(population_sum);
    auto populations_nonnegative = true;
    for (const auto & population_porosity : context.pore_porosity_begin)
      populations_nonnegative = populations_nonnegative && population_porosity >= 0.0;
    if (!std::isfinite(population_sum_raw) || !populations_nonnegative || population_sum >= 1.0)
      mooseException("In ", this->_name, ": invalid beginning pore-porosity state.");
    if (std::abs(population_sum_raw - MetaPhysicL::raw_value(total_porosity_begin)) >
        10.0 * _porosity_bound_tolerance)
      mooseException("In ",
                     this->_name,
                     ": pore-population porosities do not sum to the beginning total porosity. "
                     "population sum = ",
                     population_sum_raw,
                     ", total = ",
                     MetaPhysicL::raw_value(total_porosity_begin),
                     ".");
    for (const auto population_index : make_range(M))
      context.porosity_floor[population_index] =
          porePorosityFloor(population_index, context.pore_porosity_begin);
  }
  initializeLocalSolveScales(context);

  auto dense_limit = false;
  if constexpr (M == 1)
    dense_limit = denseLimitActive(context);
  auto point = LocalPoint<M>{};
  if constexpr (M == 1)
    point = dense_limit ? solveDenseLimit(context) : solvePorosityActiveSet(context);
  else
    point = solvePorosityActiveSet(context);

  /*
   * The coupled porous Newton solve uses a Real (raw-value) local Jacobian with AD residual
   * corrections. That transports the implicit sensitivity only asymptotically: differentiating the
   * inexact Newton iteration omits dJ terms proportional to the remaining local residual. Project
   * every converged porous AD state onto the exact implicit sensitivity while preserving the
   * converged p, q, and f_k values. The dense-limit scalar solve performs its own exact sensitivity
   * projection.
   */
  if constexpr (is_ad)
    if (!dense_limit)
      point = reconstructImplicitSensitivity(point, context);

  if constexpr (!is_ad)
    if (_compute_consistent_tangent)
      _last_consistent_tangent = computeConsistentTangent(
          point,
          context,
          _compute_substep_sensitivity && !dense_limit ? &_last_substep_sensitivity : nullptr);

  commitLocalPoint(point,
                   context,
                   elastic_strain_increment,
                   inelastic_strain_increment,
                   stress,
                   effective_inelastic_strain_increment);

  if (this->_verbose)
  {
    Moose::out << this->_name << " analytical local solve: p = " << MetaPhysicL::raw_value(point.p)
               << " q = " << MetaPhysicL::raw_value(point.q);
    for (const auto population_index : make_range(M))
      Moose::out << " f_" << population_index << " = "
                 << MetaPhysicL::raw_value(point.pore_porosity[population_index]);
    Moose::out << " f = " << MetaPhysicL::raw_value(populationSum(point.pore_porosity))
               << " dense_limit = " << dense_limit;
    for (const auto population_index : make_range(M))
      Moose::out << " population_" << population_index
                 << "_floor = " << point.floor_active[population_index];
    Moose::out << " hydro_scale = "
               << MetaPhysicL::raw_value(gaugeStressScale(point.q, point.hydrostatic_stress))
               << " constitutive_dt = " << this->constitutiveTimeStep()
               << " global_dt = " << this->globalTimeStep() << " shared_dt = " << this->_dt
               << " ordinary_convergence_norm = "
               << convergenceResidualNorm(point.residual, context, _local_newton_tolerance)
               << " stagnation_convergence_norm = "
               << convergenceResidualNorm(
                      point.residual, context, _local_newton_stagnation_tolerance);
    for (const auto population_index : make_range(M))
      Moose::out << " porosity_variable_scale = "
                 << context.porosity_variable_scale[population_index]
                 << " porosity_merit_scale = " << context.porosity_merit_scale[population_index]
                 << " porosity_convergence_scale = "
                 << context.porosity_convergence_scale[population_index];
    Moose::out << std::endl;
  }
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::updateStateOneStep(
    GenericRankTwoTensor<is_ad> & elastic_strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const GenericRankTwoTensor<is_ad> & elastic_strain_old,
    GenericReal<is_ad> & effective_inelastic_strain_increment)
{
  if constexpr (!is_ad)
    if (_compute_substep_sensitivity)
    {
      _last_substep_sensitivity = ScalarSubstepSensitivity{};
      _last_substep_sensitivity.porosity_trial_strain.zero();
      _last_substep_sensitivity.stress_porosity_begin.zero();
    }

  if constexpr (N > 1)
    if (solveAllPorePopulations())
    {
      updateStateOneStepLocal<N>(elastic_strain_increment,
                                 inelastic_strain_increment,
                                 stress,
                                 elasticity_tensor,
                                 elastic_strain_old,
                                 effective_inelastic_strain_increment);
      return;
    }

  updateStateOneStepLocal<1>(elastic_strain_increment,
                             inelastic_strain_increment,
                             stress,
                             elasticity_tensor,
                             elastic_strain_old,
                             effective_inelastic_strain_increment);
}

template <bool is_ad, unsigned int N>
unsigned int
PorousViscoplasticityStressUpdateTempl<is_ad, N>::estimateNumberSubsteps(
    const GenericRankTwoTensor<is_ad> & stress)
{
  const auto matrix_hydro_stress = matrixHydroStress(stress);
  const auto hydrostatic_stress =
      solveAllPorePopulations()
          ? evaluatePorePopulationHydrostaticStress(matrix_hydro_stress,
                                                    porePorosityState(_intermediate_porosity))
          : evaluateHydrostaticStress(matrix_hydro_stress, _intermediate_porosity);

  return estimateNumberSubstepsFromState(stress, hydrostatic_stress, _intermediate_porosity);
}

template <bool is_ad, unsigned int N>
unsigned int
PorousViscoplasticityStressUpdateTempl<is_ad, N>::estimateNumberSubstepsFromState(
    const GenericRankTwoTensor<is_ad> & stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & porosity)
{
  validateHydrostaticStressState(hydrostatic_stress, "local substep estimate");

  const auto dev_stress = stress.deviatoric();
  const auto equiv_stress = equivalentStress(dev_stress);
  if (!hasViscoplasticDrive(equiv_stress, hydrostatic_stress, porosity))
    return 1;

  const auto stress_scale = gaugeStressScale(equiv_stress, hydrostatic_stress);
  if (stress_scale > _maximum_stress_magnitude)
    mooseException("In ",
                   _name,
                   ": equivalent stress (",
                   MetaPhysicL::raw_value(stress_scale),
                   ") is higher than maximum_stress_magnitude (",
                   _maximum_stress_magnitude,
                   ") while estimating local substeps.\nCutting time step.");

  auto estimated_effective_increment = Real(0.0);
  for (auto law_index = std::size_t{0}; law_index < _creep_laws.size(); ++law_index)
  {
    const auto coefficient = creepCoefficient(law_index);
    if (MetaPhysicL::raw_value(coefficient) == 0.0)
      continue;

    const auto & law = _creep_laws[law_index];
    const auto gauge_stress = computeGaugeStress(equiv_stress, hydrostatic_stress, porosity, law);
    estimated_effective_increment +=
        std::abs(MetaPhysicL::raw_value(computeCreepRate(law, coefficient, gauge_stress))) *
        this->globalTimeStep();
  }

  if (!std::isfinite(estimated_effective_increment))
    mooseException("In ",
                   _name,
                   ": nonfinite predicted effective inelastic increment while "
                   "estimating local substeps.");

  const auto target_increment = _substep_tolerance * this->_max_inelastic_increment;
  const auto estimated_number_substeps = computeRequiredSubsteps(estimated_effective_increment);

  if (_verbose && estimated_number_substeps > 1)
  {
    Moose::out << "Porous viscoplastic substep predictor at element " << this->_current_elem->id()
               << " _qp=" << _qp << " position=" << _q_point[_qp]
               << " global_dt=" << this->globalTimeStep()
               << " hydro_population_count=" << hydrostatic_stress.population_count
               << " hydro_scale=" << MetaPhysicL::raw_value(stress_scale)
               << " q=" << MetaPhysicL::raw_value(equiv_stress)
               << " porosity=" << MetaPhysicL::raw_value(porosity)
               << " target_increment=" << target_increment
               << " estimated_increment=" << estimated_effective_increment
               << " estimated_substeps=" << estimated_number_substeps << '\n';
    for (auto law_index = std::size_t{0}; law_index < _creep_laws.size(); ++law_index)
    {
      const auto coefficient = creepCoefficient(law_index);
      const auto coefficient_raw = MetaPhysicL::raw_value(coefficient);
      if (coefficient_raw == 0.0)
      {
        Moose::out << "  law " << law_index << ": n=" << _creep_laws[law_index].power
                   << " coefficient=0 gauge_stress=0 creep_rate=0 predicted_increment=0\n";
        continue;
      }

      const auto & law = _creep_laws[law_index];
      const auto gauge_stress = computeGaugeStress(equiv_stress, hydrostatic_stress, porosity, law);
      const auto creep_rate =
          std::abs(MetaPhysicL::raw_value(computeCreepRate(law, coefficient, gauge_stress)));
      Moose::out << "  law " << law_index << ": n=" << law.power
                 << " coefficient=" << coefficient_raw
                 << " gauge_stress=" << MetaPhysicL::raw_value(gauge_stress)
                 << " creep_rate=" << creep_rate
                 << " predicted_increment=" << creep_rate * this->globalTimeStep() << '\n';
    }
  }

  return estimated_number_substeps;
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::substepControlIncrement(
    const GenericReal<is_ad> & effective_inelastic_strain_increment,
    const GenericRankTwoTensor<is_ad> & raw_inelastic_strain_increment,
    const GenericRankTwoTensor<is_ad> & admitted_inelastic_strain_increment,
    const bool constrained) const
{
  using std::max;
  using std::min;
  using std::sqrt;

  const auto effective_increment =
      std::abs(MetaPhysicL::raw_value(effective_inelastic_strain_increment));
  if (!std::isfinite(effective_increment))
    mooseException("In ", this->_name, ": nonfinite effective inelastic increment.");

  if (!constrained || effective_increment == 0.0)
    return effective_increment;

  const auto raw_norm_squared = MetaPhysicL::raw_value(
      raw_inelastic_strain_increment.doubleContraction(raw_inelastic_strain_increment));
  const auto admitted_norm_squared = MetaPhysicL::raw_value(
      admitted_inelastic_strain_increment.doubleContraction(admitted_inelastic_strain_increment));

  if (!std::isfinite(raw_norm_squared) || !std::isfinite(admitted_norm_squared))
    mooseException("In ", this->_name, ": nonfinite inelastic strain norm for substep control.");

  const auto raw_norm = sqrt(max(raw_norm_squared, 0.0));
  const auto admitted_norm = sqrt(max(admitted_norm_squared, 0.0));
  if (raw_norm <= std::numeric_limits<Real>::min())
    return admitted_norm <= std::numeric_limits<Real>::min() ? 0.0 : effective_increment;

  return effective_increment * min(1.0, admitted_norm / raw_norm);
}

template <bool is_ad, unsigned int N>
unsigned int
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeRequiredSubsteps(
    const Real effective_inelastic_strain_increment) const
{
  const auto ratio =
      effective_inelastic_strain_increment / (_substep_tolerance * this->_max_inelastic_increment);
  if (ratio <= 1.0)
    return 1;
  if (ratio >= std::numeric_limits<unsigned int>::max())
    return std::numeric_limits<unsigned int>::max();
  return static_cast<unsigned int>(std::ceil(ratio));
}

template <bool is_ad, unsigned int N>
unsigned int
PorousViscoplasticityStressUpdateTempl<is_ad, N>::estimateAdaptiveNumberSubstepsFromHistory() const
{
  const auto previous_rate = std::abs(_substep_control_inelastic_strain_rate_old[_qp]);
  if (!std::isfinite(previous_rate))
    mooseException(
        "In ", _name, ": previous accepted substep-control inelastic rate is nonfinite.");

  const auto target_increment = _substep_tolerance * this->_max_inelastic_increment;
  const auto predicted_increment = previous_rate * this->globalTimeStep();
  if (!std::isfinite(predicted_increment))
    mooseException(
        "In ", _name, ": history-based predicted effective inelastic increment is nonfinite.");

  auto predicted_substeps = computeRequiredSubsteps(predicted_increment);

  // History is only an initial guess. Never cut the global timestep solely because a lagged
  // predictor exceeds the configured local-substep budget; try the maximum allowed subdivision and
  // let the current converged constitutive response decide whether the global step is admissible.
  predicted_substeps = std::min(predicted_substeps, _maximum_number_substeps);

  if (_verbose && previous_rate > 0.0)
    Moose::out << "In " << _name << ": adaptive history substep predictor at element "
               << this->_current_elem->id() << " _qp=" << _qp << " position=" << _q_point[_qp]
               << " previous_accepted_rate=" << previous_rate
               << " global_dt=" << this->globalTimeStep()
               << " target_increment=" << target_increment
               << " predicted_increment=" << predicted_increment
               << " initial_substeps=" << predicted_substeps << std::endl;

  return predicted_substeps;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::recordEffectiveInelasticStrainRate(
    const GenericReal<is_ad> & effective_inelastic_strain_increment)
{
  if (!_adaptive_substepping)
    return;

  const auto increment = std::abs(MetaPhysicL::raw_value(effective_inelastic_strain_increment));
  if (!std::isfinite(increment))
    mooseException("In ", _name, ": converged effective inelastic strain increment is nonfinite.");

  const auto global_time_step = this->globalTimeStep();
  _effective_inelastic_strain_rate[_qp] =
      global_time_step > 0.0 ? increment / global_time_step : 0.0;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::recordSubstepControlInelasticStrainRate(
    const Real substep_control_inelastic_strain_increment)
{
  if (!std::isfinite(substep_control_inelastic_strain_increment))
    mooseException("In ", _name, ": converged substep-control inelastic increment is nonfinite.");

  const auto global_time_step = this->globalTimeStep();
  _substep_control_inelastic_strain_rate[_qp] =
      global_time_step > 0.0 ? substep_control_inelastic_strain_increment / global_time_step : 0.0;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::checkSubstepIncrement(
    const Real substep_control_inelastic_strain_increment,
    const unsigned int total_number_substeps,
    const unsigned int substep_index)
{
  if (!_adaptive_substepping)
    return;

  const auto increment = std::abs(substep_control_inelastic_strain_increment);
  if (!std::isfinite(increment))
    mooseException("In ", _name, ": nonfinite substep-control inelastic increment.");

  const auto target_increment = _substep_tolerance * this->_max_inelastic_increment;
  if (increment <= target_increment * (1.0 + 1.0e-12))
    return;

  const auto bounded_suggestion = std::min(
      computeRequiredSubsteps(total_number_substeps * increment), _maximum_number_substeps);
  const auto one_more_substep = total_number_substeps >= _maximum_number_substeps
                                    ? _maximum_number_substeps
                                    : total_number_substeps + 1;
  _suggested_number_substeps = std::max(one_more_substep, bounded_suggestion);

  if (_verbose)
    Moose::out << "In " << _name << ": actual substep-control inelastic increment " << increment
               << " in local substep " << substep_index << "/" << total_number_substeps
               << " exceeds target " << target_increment << "; suggesting "
               << _suggested_number_substeps << " substeps." << std::endl;

  mooseException("In ",
                 _name,
                 ": actual substep-control inelastic increment in local substep ",
                 substep_index,
                 "/",
                 total_number_substeps,
                 " is ",
                 increment,
                 ", which exceeds the substep target ",
                 target_increment,
                 ". Suggested retry uses ",
                 _suggested_number_substeps,
                 " substeps.");
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::updateStateSubstepInternal(
    GenericRankTwoTensor<is_ad> & strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    GenericRankTwoTensor<is_ad> & stress_new,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const RankTwoTensor & elastic_strain_old,
    const unsigned int total_number_substeps,
    const bool enforce_substep_control,
    RankFourTensor * const propagated_tangent,
    bool * const propagated_tangent_valid)
{
  mooseAssert((propagated_tangent == nullptr) == (propagated_tangent_valid == nullptr),
              "The propagated tangent and validity flag must be supplied together.");
  if (propagated_tangent)
  {
    propagated_tangent->zero();
    *propagated_tangent_valid = !porosityDependentElasticityEnabled();
  }
  _gauge_solve_state.previous_gauge_stresses.assign(_creep_laws.size(),
                                                    std::numeric_limits<Real>::quiet_NaN());
  mooseAssert(total_number_substeps > 0,
              "PorousViscoplasticityStressUpdate requires at least one local substep.");
  if (total_number_substeps > _maximum_number_substeps)
    mooseException("The number of substeps computed exceeds 'maximum_number_substeps'.");

  this->setConstitutiveTimeStep(this->globalTimeStep() / total_number_substeps);

  GenericReal<is_ad> accumulated_effective_inelastic_strain_increment = 0.0;
  auto accumulated_substep_control_inelastic_strain_increment = 0.0;
  inelastic_strain_increment.zero();

  auto elastic_state_sensitivity = RankFourTensor{};
  auto porosity_sensitivity = RankTwoTensor{};
  elastic_state_sensitivity.zero();
  porosity_sensitivity.zero();

  if (total_number_substeps == 1)
  {
    const GenericRankTwoTensor<is_ad> elastic_strain_old_ad = elastic_strain_old;
    _substep_control_inelastic_strain_increment = std::numeric_limits<Real>::quiet_NaN();
    updateStateOneStep(strain_increment,
                       inelastic_strain_increment,
                       stress_new,
                       elasticity_tensor,
                       elastic_strain_old_ad,
                       accumulated_effective_inelastic_strain_increment);
    accumulated_substep_control_inelastic_strain_increment =
        std::isfinite(_substep_control_inelastic_strain_increment)
            ? _substep_control_inelastic_strain_increment
            : std::abs(MetaPhysicL::raw_value(accumulated_effective_inelastic_strain_increment));
  }
  else
  {
    const auto strain_increment_per_step = strain_increment / total_number_substeps;

    GenericRankTwoTensor<is_ad> sub_elastic_strain_old = elastic_strain_old;
    auto sub_stress_new = elasticity_tensor * sub_elastic_strain_old;
    if (porosityDependentElasticityEnabled())
    {
      const auto beginning_elasticity =
          evaluatePorosityElasticity(elasticity_tensor, boundedBeginningPorosity()).tensor;
      sub_stress_new = beginning_elasticity * sub_elastic_strain_old;
    }

    strain_increment.zero();

    for (auto step = 0u; step < total_number_substeps; ++step)
    {
      auto sub_strain_increment = strain_increment_per_step;
      GenericRankTwoTensor<is_ad> sub_inelastic_strain_increment;
      sub_inelastic_strain_increment.zero();

      if (porosityDependentElasticityEnabled())
      {
        const auto beginning_elasticity =
            evaluatePorosityElasticity(elasticity_tensor, boundedBeginningPorosity()).tensor;
        sub_stress_new = beginning_elasticity * (sub_elastic_strain_old + sub_strain_increment);
      }
      else
        sub_stress_new += elasticity_tensor * sub_strain_increment;

      GenericReal<is_ad> sub_effective_inelastic_strain_increment = 0.0;
      _substep_control_inelastic_strain_increment = std::numeric_limits<Real>::quiet_NaN();
      updateStateOneStep(sub_strain_increment,
                         sub_inelastic_strain_increment,
                         sub_stress_new,
                         elasticity_tensor,
                         sub_elastic_strain_old,
                         sub_effective_inelastic_strain_increment);

      if (propagated_tangent && *propagated_tangent_valid)
      {
        if constexpr (is_ad)
          mooseError("Substep tangent propagation is only used by the non-AD stress update.");
        else if (!_last_substep_sensitivity.valid)
          *propagated_tangent_valid = false;
        else
        {
          auto trial_strain_sensitivity = elastic_state_sensitivity;
          const auto inverse_substeps = 1.0 / static_cast<Real>(total_number_substeps);
          for (auto i = 0u; i < 3; ++i)
            for (auto j = 0u; j < 3; ++j)
              for (auto k = 0u; k < 3; ++k)
                for (auto l = 0u; l < 3; ++l)
                  trial_strain_sensitivity(i, j, k, l) +=
                      0.5 * inverse_substeps *
                      static_cast<Real>((i == k && j == l) + (i == l && j == k));

          auto stress_sensitivity = RankFourTensor{};
          auto next_porosity_sensitivity = RankTwoTensor{};
          stress_sensitivity.zero();
          next_porosity_sensitivity.zero();

          for (auto k = 0u; k < 3; ++k)
            for (auto l = 0u; l < 3; ++l)
            {
              next_porosity_sensitivity(k, l) =
                  _last_substep_sensitivity.porosity_porosity_begin * porosity_sensitivity(k, l);
              for (auto m = 0u; m < 3; ++m)
                for (auto n = 0u; n < 3; ++n)
                  next_porosity_sensitivity(k, l) +=
                      _last_substep_sensitivity.porosity_trial_strain(m, n) *
                      trial_strain_sensitivity(m, n, k, l);

              for (auto i = 0u; i < 3; ++i)
                for (auto j = 0u; j < 3; ++j)
                {
                  stress_sensitivity(i, j, k, l) =
                      _last_substep_sensitivity.stress_porosity_begin(i, j) *
                      porosity_sensitivity(k, l);
                  for (auto m = 0u; m < 3; ++m)
                    for (auto n = 0u; n < 3; ++n)
                      stress_sensitivity(i, j, k, l) += _last_consistent_tangent(i, j, m, n) *
                                                        trial_strain_sensitivity(m, n, k, l);
                }
            }

          const auto bulk = MetaPhysicL::raw_value(
              (elasticity_tensor(0, 0, 0, 0) + 2.0 * elasticity_tensor(0, 0, 1, 1)) / 3.0);
          const auto shear = MetaPhysicL::raw_value(elasticity_tensor(0, 1, 0, 1));
          if (!(bulk > 0.0) || !(shear > 0.0) || !std::isfinite(bulk) || !std::isfinite(shear))
            *propagated_tangent_valid = false;
          else
          {
            auto next_elastic_state_sensitivity = RankFourTensor{};
            next_elastic_state_sensitivity.zero();
            for (auto k = 0u; k < 3; ++k)
              for (auto l = 0u; l < 3; ++l)
              {
                auto trace = Real(0.0);
                for (auto i = 0u; i < 3; ++i)
                  trace += stress_sensitivity(i, i, k, l);

                for (auto i = 0u; i < 3; ++i)
                  for (auto j = 0u; j < 3; ++j)
                  {
                    const auto deviatoric_stress_sensitivity =
                        stress_sensitivity(i, j, k, l) - (i == j ? trace / 3.0 : 0.0);
                    next_elastic_state_sensitivity(i, j, k, l) =
                        deviatoric_stress_sensitivity / (2.0 * shear) +
                        (i == j ? trace / (9.0 * bulk) : 0.0);
                  }
              }

            auto finite = true;
            for (auto i = 0u; i < 3; ++i)
              for (auto j = 0u; j < 3; ++j)
              {
                finite = finite && std::isfinite(next_porosity_sensitivity(i, j));
                for (auto k = 0u; k < 3; ++k)
                  for (auto l = 0u; l < 3; ++l)
                    finite = finite && std::isfinite(stress_sensitivity(i, j, k, l)) &&
                             std::isfinite(next_elastic_state_sensitivity(i, j, k, l));
              }

            if (!finite)
              *propagated_tangent_valid = false;
            else
            {
              *propagated_tangent = stress_sensitivity;
              elastic_state_sensitivity = next_elastic_state_sensitivity;
              porosity_sensitivity = next_porosity_sensitivity;
            }
          }
        }
      }

      const auto substep_control_inelastic_strain_increment =
          std::isfinite(_substep_control_inelastic_strain_increment)
              ? _substep_control_inelastic_strain_increment
              : std::abs(MetaPhysicL::raw_value(sub_effective_inelastic_strain_increment));
      if (enforce_substep_control)
        checkSubstepIncrement(
            substep_control_inelastic_strain_increment, total_number_substeps, step + 1);

      strain_increment += sub_strain_increment;
      inelastic_strain_increment += sub_inelastic_strain_increment;
      sub_elastic_strain_old += sub_strain_increment;
      if (porosityDependentElasticityEnabled())
      {
        const auto current_elasticity =
            evaluatePorosityElasticity(elasticity_tensor, boundedBeginningPorosity()).tensor;
        sub_stress_new = current_elasticity * sub_elastic_strain_old;
      }
      else
        sub_stress_new = elasticity_tensor * sub_elastic_strain_old;
      accumulated_effective_inelastic_strain_increment += sub_effective_inelastic_strain_increment;
      accumulated_substep_control_inelastic_strain_increment +=
          substep_control_inelastic_strain_increment;
      if (_verbose)
        Moose::out << this->_name << " substep " << step + 1 << "/" << total_number_substeps
                   << " dt_sub = " << this->constitutiveTimeStep()
                   << " global_dt = " << this->globalTimeStep() << " shared_dt = " << _dt
                   << " effective inelastic increment = "
                   << MetaPhysicL::raw_value(sub_effective_inelastic_strain_increment)
                   << " substep control increment = " << substep_control_inelastic_strain_increment
                   << " effective hydrostatic stress = "
                   << MetaPhysicL::raw_value(effectiveHydroStress(_hydro_stress)) << std::endl;
    }

    stress_new = sub_stress_new;
  }

  _effective_inelastic_strain[_qp] =
      _effective_inelastic_strain_old[_qp] + accumulated_effective_inelastic_strain_increment;
  _inelastic_strain[_qp] = _inelastic_strain_old[_qp] + inelastic_strain_increment;

  this->computeStressFinalize(inelastic_strain_increment);
  recordEffectiveInelasticStrainRate(accumulated_effective_inelastic_strain_increment);
  recordSubstepControlInelasticStrainRate(accumulated_substep_control_inelastic_strain_increment);

  // With one substep, finalize the accepted trial state before the
  // adaptive a-posteriori check requests a transactional retry.
  if (enforce_substep_control && total_number_substeps == 1)
    checkSubstepIncrement(accumulated_substep_control_inelastic_strain_increment, 1, 1);

  this->resetConstitutiveTimeStep();
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::updateStateSubstep(
    GenericRankTwoTensor<is_ad> & strain_increment,
    GenericRankTwoTensor<is_ad> & inelastic_strain_increment,
    const GenericRankTwoTensor<is_ad> & /*rotation_increment*/,
    GenericRankTwoTensor<is_ad> & stress_new,
    const RankTwoTensor & /*stress_old*/,
    const GenericRankFourTensor<is_ad> & elasticity_tensor,
    const RankTwoTensor & elastic_strain_old,
    const bool compute_full_tangent_operator,
    RankFourTensor & tangent_operator)
{
  this->resetConstitutiveTimeStep();
  const auto snapshot =
      captureConstitutiveState(strain_increment, inelastic_strain_increment, stress_new);
  const auto restore =
      [this, &snapshot, &strain_increment, &inelastic_strain_increment, &stress_new]()
  { restoreConstitutiveState(snapshot, strain_increment, inelastic_strain_increment, stress_new); };
  const auto tangent_requested = !is_ad && compute_full_tangent_operator;
  _compute_consistent_tangent = false;
  _compute_substep_sensitivity = false;

  // Initialize this model's substep porosity from inelastic increments already computed by other
  // inelastic models. Each successful local p-q-f solve commits the next porosity state directly.
  this->updateIntermediatePorosity(snapshot.strain_increment);
  const auto beginning_porosity = _intermediate_porosity;

  auto estimate_stress = snapshot.stress;
  if (porosityDependentElasticityEnabled())
  {
    const GenericRankTwoTensor<is_ad> elastic_strain_old_ad = elastic_strain_old;
    const auto beginning_elasticity =
        evaluatePorosityElasticity(elasticity_tensor, boundedBeginningPorosity()).tensor;
    estimate_stress = beginning_elasticity * (elastic_strain_old_ad + snapshot.strain_increment);
  }

  auto number_substeps = _adaptive_substepping ? estimateAdaptiveNumberSubstepsFromHistory()
                                               : estimateNumberSubsteps(estimate_stress);

  std::string last_failure_message = "no constitutive failure was captured";
  auto last_failure_substeps = 0u;

  auto accepted = false;
  while (true)
  {
    if (number_substeps > _maximum_number_substeps)
      mooseException("In ",
                     _name,
                     ": estimated number of viscoplastic substeps (",
                     number_substeps,
                     ") exceeds maximum_number_substeps (",
                     _maximum_number_substeps,
                     "). Cutting global time step.");

    restore();
    inelastic_strain_increment.zero();
    _intermediate_porosity = beginning_porosity;
    _suggested_number_substeps = 0;

    try
    {
      // A single accepted substep can use the existing exact analytical tangent. For multiple
      // substeps, defer tangent construction until the complete accepted path is known.
      _compute_consistent_tangent = tangent_requested && number_substeps == 1;
      updateStateSubstepInternal(strain_increment,
                                 inelastic_strain_increment,
                                 stress_new,
                                 elasticity_tensor,
                                 elastic_strain_old,
                                 number_substeps,
                                 true);
      accepted = true;
      break;
    }
    catch (const MooseException & exception)
    {
      if (!_adaptive_substepping)
        throw;

      const auto suggested_number_substeps = _suggested_number_substeps;
      last_failure_message = exception.what();
      last_failure_substeps = number_substeps;
      restore();

      if (number_substeps >= _maximum_number_substeps)
        break;

      if (suggested_number_substeps > number_substeps)
        number_substeps = suggested_number_substeps;
      else
        number_substeps = number_substeps > _maximum_number_substeps / 2 ? _maximum_number_substeps
                                                                         : 2 * number_substeps;

      if (_verbose)
        Moose::out << "In " << _name << ": adaptive viscoplastic integration with "
                   << last_failure_substeps << " substeps failed:\n"
                   << last_failure_message << "\nRetrying with " << number_substeps << " substeps."
                   << std::endl;
    }
  }

  if (!accepted)
  {
    const auto last_constitutive_dt = last_failure_substeps > 0
                                          ? this->globalTimeStep() / last_failure_substeps
                                          : this->globalTimeStep();
    mooseException("In ",
                   _name,
                   ": adaptive viscoplastic substepping failed after reaching "
                   "maximum_number_substeps = ",
                   _maximum_number_substeps,
                   ".\nLast constitutive failure:\n  attempted substeps = ",
                   last_failure_substeps,
                   "\n  constitutive dt = ",
                   last_constitutive_dt,
                   "\n  element = ",
                   this->_current_elem->id(),
                   "\n  qp = ",
                   _qp,
                   "\n  position = ",
                   _q_point[_qp],
                   "\n  cause:\n",
                   last_failure_message,
                   "\nCutting global time step.");
  }

  if constexpr (!is_ad)
    if (tangent_requested)
    {
      if (number_substeps == 1)
        tangent_operator = _last_consistent_tangent;
      else
      {
        const auto accepted_stress = stress_new;
        _compute_consistent_tangent = false;
        auto propagated_tangent = std::optional<RankFourTensor>{};
        if (_use_propagated_substep_tangent)
          propagated_tangent =
              computePropagatedSubsteppedConsistentTangent(snapshot,
                                                           beginning_porosity,
                                                           strain_increment,
                                                           inelastic_strain_increment,
                                                           stress_new,
                                                           elasticity_tensor,
                                                           elastic_strain_old,
                                                           number_substeps);

        if (propagated_tangent)
          tangent_operator = *propagated_tangent;
        else
          tangent_operator = computeSubsteppedConsistentTangent(snapshot,
                                                                beginning_porosity,
                                                                accepted_stress,
                                                                strain_increment,
                                                                inelastic_strain_increment,
                                                                stress_new,
                                                                elasticity_tensor,
                                                                elastic_strain_old,
                                                                number_substeps);
      }
    }
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::asymptoticGaugeStress(
    const Real q,
    const HydrostaticStressState & hydrostatic_stress,
    const Real f,
    const CreepLaw & law)
{
  using std::abs;
  using std::pow;
  using std::sqrt;

  const auto alpha = law.power_factor;
  const auto A = 1.0 + 2.0 * f / 3.0;
  const auto denominator = 1.0 - (1.0 + alpha) * f + alpha * Utility::pow<2>(f);

  auto lambda_q = 0.0;
  if (denominator > 0.0)
    lambda_q = q * sqrt(A / denominator);

  auto maximum_hydro = 0.0;
  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto population = hydrostatic_stress.populations[population_index];
    if (population.fraction <= 0.0)
      continue;

    maximum_hydro =
        std::max(maximum_hydro, abs(MetaPhysicL::raw_value(population.effective_hydro_stress)));
  }

  auto lambda_h = 0.0;
  if (maximum_hydro > 0.0)
  {
    if (law.power == 3.0)
      // n = 3 gives n^n = 27 and 1 / (n + 1) = 1 / 4; avoid two general pow() calls
      // in the hot root-solve initialization path.
      lambda_h = 1.5 * maximum_hydro * sqrt(sqrt(f / 27.0));
    else
    {
      const auto n_to_n = pow(law.power, law.power);
      lambda_h = 1.5 * maximum_hydro * pow(f / n_to_n, 1.0 / (law.power + 1.0));
    }
  }

  return std::max(lambda_q, lambda_h);
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::initialGuess(
    const GenericReal<is_ad> & effective_trial_stress)
{
  /*
   * Gauge-root values are solved on primal Real values for both AD and non-AD builds. AD
   * sensitivity is reconstructed explicitly after convergence, so carrying GenericReal arithmetic
   * through the initial-guess estimate only adds work without changing the scalar solve.
   */
  const auto q = MetaPhysicL::raw_value(effective_trial_stress);
  const auto scale = gaugeStressScaleRaw(q, _gauge_solve_state.hydrostatic_stress);
  if (!_gauge_solve_state.law || _gauge_solve_state.porosity <= 0.0)
    return GenericReal<is_ad>(scale);

  const auto & law = *_gauge_solve_state.law;
  const auto asymptote = asymptoticGaugeStress(q,
                                               _gauge_solve_state.hydrostatic_stress,
                                               MetaPhysicL::raw_value(_gauge_solve_state.porosity),
                                               law);

  const auto minimum = std::max(q, scale / _maximum_gauge_ratio);
  const auto maximum = scale * _maximum_gauge_ratio;
  auto guess = std::min(std::max(asymptote, minimum), maximum);

  /*
   * Adjacent local Newton and line-search points normally perturb p, q, and f only modestly. Reuse
   * the preceding converged root for the same exponent when it remains admissible and within a
   * conservative factor of four of the analytical estimate. The inherited safeguarded Newton solve
   * still owns convergence and bracketing; this changes only its starting value.
   */
  auto previous_gauge = std::numeric_limits<Real>::quiet_NaN();
  for (auto law_index = std::size_t{0};
       law_index < _creep_laws.size() &&
       law_index < _gauge_solve_state.previous_gauge_stresses.size();
       ++law_index)
    if (_creep_laws[law_index].power == law.power &&
        std::isfinite(_gauge_solve_state.previous_gauge_stresses[law_index]))
    {
      previous_gauge = _gauge_solve_state.previous_gauge_stresses[law_index];
      break;
    }

  if (std::isfinite(previous_gauge) && previous_gauge >= minimum && previous_gauge <= maximum &&
      previous_gauge >= 0.25 * guess && previous_gauge <= 4.0 * guess)
  {
    guess = previous_gauge;
  }

  return GenericReal<is_ad>(guess);
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::maximumPermissibleValue(
    const GenericReal<is_ad> & effective_trial_stress) const
{
  if constexpr (is_ad)
    return GenericReal<is_ad>(gaugeStressScaleRaw(MetaPhysicL::raw_value(effective_trial_stress),
                                                  _gauge_solve_state.hydrostatic_stress) *
                              _maximum_gauge_ratio);
  else
    return gaugeStressScale(effective_trial_stress, _gauge_solve_state.hydrostatic_stress) *
           _maximum_gauge_ratio;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::minimumPermissibleValue(
    const GenericReal<is_ad> & effective_trial_stress) const
{
  /*
   * Lambda must remain positive because M contains 1/Lambda. Retain Lambda >= q,
   * but when q=0 use a small positive floor based on the pressure/deviatoric
   * stress scale. Increasing maximum_gauge_ratio widens this admissible range.
   */
  if constexpr (is_ad)
  {
    const auto q = MetaPhysicL::raw_value(effective_trial_stress);
    const auto positive_floor =
        gaugeStressScaleRaw(q, _gauge_solve_state.hydrostatic_stress) / _maximum_gauge_ratio;
    return GenericReal<is_ad>(std::max(q, positive_floor));
  }
  else
  {
    auto minimum = effective_trial_stress;
    const auto positive_floor =
        gaugeStressScale(effective_trial_stress, _gauge_solve_state.hydrostatic_stress) /
        _maximum_gauge_ratio;
    if (positive_floor > minimum)
      minimum = positive_floor;

    return minimum;
  }
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::gaugeStressScaleRaw(
    const Real equiv_stress, const HydrostaticStressState & hydrostatic_stress) const
{
  auto scale = equiv_stress;
  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    if (MetaPhysicL::raw_value(population.fraction) <= 0.0)
      continue;

    scale = std::max(scale, std::abs(MetaPhysicL::raw_value(population.effective_hydro_stress)));
  }

  return std::max(scale, _minimum_stress_magnitude);
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::reconstructGaugeStressSensitivity(
    const Real gauge_stress,
    const GenericReal<is_ad> & equiv_stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & porosity,
    const CreepLaw & law) const
{
  auto reconstructed = GenericReal<is_ad>(gauge_stress);
  if constexpr (is_ad)
  {
    auto derivative = GenericReal<is_ad>(0.0);
    const auto residual = computeGaugeResidual(
        equiv_stress, reconstructed, hydrostatic_stress, porosity, law, derivative);
    const auto derivative_raw = MetaPhysicL::raw_value(derivative);
    if (_verbose)
      Moose::out << "in computeResidual:\n"
                 << "  position: " << _q_point[_qp]
                 << " porosity: " << MetaPhysicL::raw_value(porosity)
                 << " equiv_stress: " << MetaPhysicL::raw_value(equiv_stress)
                 << " trial_gauge: " << gauge_stress << " power: " << law.power
                 << " populations: " << hydrostatic_stress.population_count
                 << "\n  residual: " << MetaPhysicL::raw_value(residual)
                 << " derivative: " << derivative_raw << std::endl;
    if (!std::isfinite(derivative_raw) || std::abs(derivative_raw) < 1.0e-30)
      mooseException("In ",
                     this->_name,
                     ": singular gauge residual derivative during AD sensitivity reconstruction. "
                     "dF/dLambda = ",
                     derivative_raw,
                     ".");

    // Remove the already-converged primal residual and retain only its AD derivative payload.
    const auto residual_derivative_only = residual - MetaPhysicL::raw_value(residual);
    reconstructed -= residual_derivative_only / derivative_raw;
  }
  return reconstructed;
}

template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeResidual(
    const GenericReal<is_ad> & equiv_stress, const GenericReal<is_ad> & trial_gauge)
{
  mooseAssert(_gauge_solve_state.law, "Gauge-stress solve does not have an active creep law.");

  // The inner gauge root is a primal scalar solve for both AD and non-AD materials. AD sensitivity
  // is reconstructed explicitly after convergence, so use the same Real-only residual kernel in
  // both builds rather than maintaining a second generic-arithmetic root path.
  const auto trial_gauge_raw = MetaPhysicL::raw_value(trial_gauge);
  if (!(trial_gauge_raw > 0.0) || !std::isfinite(trial_gauge_raw))
  {
    _derivative = std::numeric_limits<Real>::quiet_NaN();
    return std::numeric_limits<Real>::quiet_NaN();
  }

  auto derivative = 0.0;
  const auto residual =
      computeGaugeResidual<Real>(MetaPhysicL::raw_value(equiv_stress),
                                 trial_gauge_raw,
                                 _gauge_solve_state.hydrostatic_stress,
                                 MetaPhysicL::raw_value(_gauge_solve_state.porosity),
                                 *_gauge_solve_state.law,
                                 derivative);
  _derivative = GenericReal<is_ad>(derivative);
  return GenericReal<is_ad>(residual);
}

template <bool is_ad, unsigned int N>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::LpsPopulationTerms
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeLpsPopulationTerms(
    const CreepLaw & law,
    const GenericReal<is_ad> & gauge_stress,
    const GenericReal<is_ad> & effective_hydro_stress,
    const bool second_derivatives)
{
  using std::abs;

  auto t = LpsPopulationTerms{};
  const auto & lambda = gauge_stress;
  const auto & p_eff = effective_hydro_stress;

  if (law.power == 1.0)
  {
    // For the linear law Z = 1 + (3 p_eff / 2 Lambda)^2. Differentiate this expression
    // directly in signed pressure so the exact finite curvature is retained at p_eff = 0.
    constexpr auto beta_squared = 2.25;
    const auto pressure_ratio_squared = Utility::pow<2>(p_eff / lambda);
    t.Z = 1.0 + beta_squared * pressure_ratio_squared;
    t.Z_lambda = -2.0 * beta_squared * pressure_ratio_squared / lambda;
    t.Z_p = 2.0 * beta_squared * p_eff / Utility::pow<2>(lambda);
    if (second_derivatives)
    {
      t.Z_lambdalambda = 6.0 * beta_squared * pressure_ratio_squared / Utility::pow<2>(lambda);
      t.Z_lambdap = -4.0 * beta_squared * p_eff / Utility::pow<3>(lambda);
      t.Z_pp = 2.0 * beta_squared / Utility::pow<2>(lambda);
    }
    return t;
  }

  const auto alpha = law.power_factor;
  const auto M = abs(p_eff) / lambda;
  const auto sign_p = p_eff > 0.0 ? Real(1.0) : (p_eff < 0.0 ? Real(-1.0) : Real(0.0));

  const auto h = computeH(law.power, M, second_derivatives);
  t.Z = h.value + alpha / h.value;
  const auto dZ_dM = h.first * (1.0 - alpha / Utility::pow<2>(h.value));

  const auto M_lambda = -M / lambda;
  const auto M_p = sign_p / lambda;
  t.Z_lambda = dZ_dM * M_lambda;
  t.Z_p = dZ_dM * M_p;

  if (second_derivatives)
  {
    const auto d2Z_dM2 = h.second * (1.0 - alpha / Utility::pow<2>(h.value)) +
                         2.0 * alpha * Utility::pow<2>(h.first) / Utility::pow<3>(h.value);
    const auto M_lambdalambda = 2.0 * M / Utility::pow<2>(lambda);
    const auto M_lambdap = -sign_p / Utility::pow<2>(lambda);
    t.Z_lambdalambda = d2Z_dM2 * Utility::pow<2>(M_lambda) + dZ_dM * M_lambdalambda;
    t.Z_lambdap = d2Z_dM2 * M_lambda * M_p + dZ_dM * M_lambdap;
    t.Z_pp = d2Z_dM2 * Utility::pow<2>(M_p);
  }
  return t;
}

template <bool is_ad, unsigned int N>
template <std::size_t M>
typename PorousViscoplasticityStressUpdateTempl<is_ad, N>::template LpsCreepResponse<M>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::evaluateLpsCreepResponse(
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & equiv_stress,
    const GenericRankTwoTensor<is_ad> & dev_direction,
    const PopulationState<M> & pore_porosity,
    const bool derivatives)
{
  using std::abs;

  auto response = LpsCreepResponse<M>{};
  response.inelastic_strain_increment.zero();
  for (auto & derivative : response.dinelastic_dx)
    derivative.zero();

  const auto total_porosity = populationSum(pore_porosity);
  const auto dev_stress = dev_direction * equiv_stress;
  const auto A = 1.0 + 2.0 * total_porosity / 3.0;
  constexpr auto dA_df = 2.0 / 3.0;

  for (auto law_index = std::size_t{0}; law_index < _creep_laws.size(); ++law_index)
  {
    const auto coefficient = creepCoefficient(law_index);
    if (MetaPhysicL::raw_value(coefficient) == 0.0)
      continue;

    const auto & law = _creep_laws[law_index];
    const auto gauge_stress =
        computeGaugeStress(equiv_stress, hydrostatic_stress, total_porosity, law);
    const auto lps = computeLpsDerivatives(
        gauge_stress, hydrostatic_stress, equiv_stress, pore_porosity, law, derivatives);

    const auto scaled_F_lambda_raw = MetaPhysicL::raw_value(gauge_stress * lps.F_lambda);
    if (!std::isfinite(scaled_F_lambda_raw) || abs(scaled_F_lambda_raw) < 1.0e-12)
      mooseException("In ",
                     this->_name,
                     ": singular LPS derivative Lambda*dF/dLambda = ",
                     scaled_F_lambda_raw,
                     " for creep law ",
                     law_index,
                     ".");

    const auto dev_factor = 3.0 * A / Utility::pow<2>(gauge_stress);
    const auto B = this->_identity_two * (lps.F_p / 3.0) + dev_stress * dev_factor;
    const auto creep_rate = computeCreepRate(law, coefficient, gauge_stress);
    const auto W = -this->constitutiveTimeStep() * creep_rate / lps.F_lambda;

    response.inelastic_strain_increment += B * W;
    response.effective_inelastic_strain_increment += creep_rate * this->constitutiveTimeStep();
    for (const auto population_index : make_range(M))
      response.population_volumetric_strain_increment[population_index] +=
          lps.population_F_p[population_index] * W;

    if (!derivatives)
      continue;

    std::array<GenericReal<is_ad>, LOCAL_SYSTEM_SIZE<M>> dgauge_dx{};
    dgauge_dx[P_INDEX] = -lps.F_p / lps.F_lambda;
    dgauge_dx[Q_INDEX] = -lps.F_q / lps.F_lambda;
    for (const auto population_index : make_range(M))
      dgauge_dx[POROSITY_INDEX + population_index] =
          -lps.F_porosity[population_index] / lps.F_lambda;

    const auto dev_factor_lambda = -2.0 * dev_factor / gauge_stress;

    for (auto x_index = 0u; x_index < LOCAL_SYSTEM_SIZE<M>; ++x_index)
    {
      const auto dp_dx = x_index == P_INDEX ? Real(1.0) : Real(0.0);
      const auto dq_dx = x_index == Q_INDEX ? Real(1.0) : Real(0.0);
      const auto porosity_index =
          x_index >= POROSITY_INDEX ? static_cast<int>(x_index - POROSITY_INDEX) : -1;
      const auto df_dx = porosity_index >= 0 ? Real(1.0) : Real(0.0);

      auto dFp_dx = lps.F_lambdap * dgauge_dx[x_index] + lps.F_pp * dp_dx;
      auto dFlambda_dx =
          lps.F_lambdalambda * dgauge_dx[x_index] + lps.F_lambdap * dp_dx + lps.F_lambdaq * dq_dx;
      if (porosity_index >= 0)
      {
        dFp_dx += lps.F_pporosity[porosity_index];
        dFlambda_dx += lps.F_lambdaporosity[porosity_index];
      }

      const auto ddev_factor_dx = dev_factor_lambda * dgauge_dx[x_index] +
                                  3.0 * dA_df * df_dx / Utility::pow<2>(gauge_stress);
      const auto ddev_stress_dx = dev_direction * dq_dx;
      const auto dB_dx = this->_identity_two * (dFp_dx / 3.0) + dev_stress * ddev_factor_dx +
                         ddev_stress_dx * dev_factor;
      const auto dW_dx =
          W * (law.power * dgauge_dx[x_index] / gauge_stress - dFlambda_dx / lps.F_lambda);

      response.dinelastic_dx[x_index] += B * dW_dx + dB_dx * W;

      for (const auto population_index : make_range(M))
      {
        auto dpopulation_Fp_dx = lps.population_F_lambdap[population_index] * dgauge_dx[x_index] +
                                 lps.population_F_pp[population_index] * dp_dx;
        if (porosity_index >= 0)
          dpopulation_Fp_dx += lps.population_F_pporosity[population_index][porosity_index];

        response.dpopulation_volumetric_dx[population_index][x_index] +=
            lps.population_F_p[population_index] * dW_dx + dpopulation_Fp_dx * W;
      }
    }
  }

  return response;
}
template <bool is_ad, unsigned int N>
GenericReal<is_ad>
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeGaugeStress(
    const GenericReal<is_ad> & equiv_stress,
    const HydrostaticStressState & hydrostatic_stress,
    const GenericReal<is_ad> & porosity,
    const CreepLaw & law)
{
  using std::abs;
  using std::sqrt;

  if (porosity == 0.0)
    return equiv_stress;

  auto has_hydrostatic_drive = false;
  const auto population_count = hydrostatic_stress.population_count;
  for (auto population_index = 0u; population_index < population_count; ++population_index)
  {
    const auto & population = hydrostatic_stress.populations[population_index];
    if (population.fraction > 0.0 && abs(population.effective_hydro_stress) > 0.0)
    {
      has_hydrostatic_drive = true;
      break;
    }
  }

  auto gauge_stress = equiv_stress;
  if (law.power == 1.0)
  {
    auto weighted_hydrostatic_stress_squared = GenericReal<is_ad>(0.0);
    for (auto population_index = 0u; population_index < population_count; ++population_index)
    {
      const auto & population = hydrostatic_stress.populations[population_index];
      if (population.fraction > 0.0)
        weighted_hydrostatic_stress_squared +=
            population.fraction * Utility::pow<2>(population.effective_hydro_stress);
    }

    const auto A = 1.0 + 2.0 * porosity / 3.0;
    gauge_stress = sqrt((A * Utility::pow<2>(equiv_stress) +
                         2.25 * porosity * weighted_hydrostatic_stress_squared) /
                        (1.0 - porosity));
  }
  else if (!has_hydrostatic_drive)
  {
    const auto A = 1.0 + 2.0 * porosity / 3.0;
    gauge_stress = equiv_stress * sqrt(A) /
                   sqrt(1.0 - (1.0 + law.power_factor) * porosity +
                        law.power_factor * Utility::pow<2>(porosity));
  }
  else
  {
    _gauge_solve_state.hydrostatic_stress = hydrostatic_stress;
    _gauge_solve_state.porosity = porosity;
    _gauge_solve_state.law = &law;

    this->returnMappingSolve(equiv_stress, gauge_stress, _console);
    if constexpr (is_ad)
      gauge_stress = reconstructGaugeStressSensitivity(
          MetaPhysicL::raw_value(gauge_stress), equiv_stress, hydrostatic_stress, porosity, law);

    const auto converged_gauge = MetaPhysicL::raw_value(gauge_stress);
    for (auto law_index = std::size_t{0};
         law_index < _creep_laws.size() &&
         law_index < _gauge_solve_state.previous_gauge_stresses.size();
         ++law_index)
      if (_creep_laws[law_index].power == law.power)
        _gauge_solve_state.previous_gauge_stresses[law_index] = converged_gauge;
  }

  mooseAssert(gauge_stress >= equiv_stress,
              "Gauge stress calculated in inner Newton solve is less than the equivalent stress.");
  return gauge_stress;
}

template <bool is_ad, unsigned int N>
void
PorousViscoplasticityStressUpdateTempl<is_ad, N>::outputIterationSummary(
    std::stringstream * iter_output, const unsigned int total_it)
{
  if (iter_output)
    *iter_output << "At element " << this->_current_elem->id() << " _qp=" << _qp << " Coordinates "
                 << _q_point[_qp] << " block=" << this->_current_elem->subdomain_id() << '\n';

  SingleVariableReturnMappingSolutionTempl<is_ad>::outputIterationSummary(iter_output, total_it);
}

template <bool is_ad, unsigned int N>
Real
PorousViscoplasticityStressUpdateTempl<is_ad, N>::computeReferenceResidual(
    const GenericReal<is_ad> & /*effective_trial_stress*/,
    const GenericReal<is_ad> & /*gauge_stress*/)
{
  // The porous gauge residual is dimensionless, so its relative convergence reference must also be
  // dimensionless. Using Lambda here would make the convergence criterion depend on stress units.
  return 1.0;
}

template class PorousViscoplasticityStressUpdateTempl<false, 1>;
template class PorousViscoplasticityStressUpdateTempl<true, 1>;
template class PorousViscoplasticityStressUpdateTempl<false, 2>;
template class PorousViscoplasticityStressUpdateTempl<true, 2>;
