//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "UpdatedLagrangianStressDivergence.h"

registerMooseObject("SolidMechanicsApp", UpdatedLagrangianStressDivergence);

template <class G>
UpdatedLagrangianStressDivergenceBase<G>::UpdatedLagrangianStressDivergenceBase(
    const InputParameters & parameters)
  : LagrangianStressDivergenceBase(parameters),
    _stress(getMaterialPropertyByName<RankTwoTensor>(_base_name + "cauchy_stress")),
    _material_jacobian(getMaterialPropertyByName<RankFourTensor>(_base_name + "cauchy_jacobian")),

    // Assembly quantities in the reference frame for stabilization
    _assembly_undisplaced(_fe_problem.assembly(_tid, this->_sys.number())),
    _grad_phi_undisplaced(_assembly_undisplaced.gradPhi()),
    _JxW_undisplaced(_assembly_undisplaced.JxW()),
    _coord_undisplaced(_assembly_undisplaced.coordTransformation()),
    _q_point_undisplaced(_assembly_undisplaced.qPoints())
{
  // The use_displaced_mesh <-> large_kinematics consistency check lives in initialSetup(), since
  // large_kinematics is derived from the strain calculator's guarantee (not available in the
  // constructor).

  // TODO: add weak plane stress support
  if (_out_of_plane_strain)
    mooseError("The UpdatedLagrangianStressDivergence kernels do not yet support the weak plane "
               "stress formulation. Please use the TotalLagrangianStressDivergecen kernels.");

  // The UL push-forward in `precalculateJacobianDisplacement` uses `_F_avg` (= avg(F_ust))
  // for the spatial-to-reference frame mapping; combining it with the incremental F-bar
  // chain (which expects `_avg_grad_trial` to represent deltaf_avg, not deltaF_avg) hasn't been
  // worked out yet. Use Total Lagrangian for incremental F-bar.
  if (_stabilize_strain && _F_bar_mode == FBarMode::Incremental)
    mooseError("`F_bar_mode = incremental` is not yet supported with the UpdatedLagrangian "
               "kernels; use TotalLagrangianStressDivergence (or `F_bar_mode = total`).");
}

template <class G>
RankTwoTensor
UpdatedLagrangianStressDivergenceBase<G>::gradTest(unsigned int component)
{
  // F-bar doesn't modify the test function
  return G::gradOp(component, _grad_test[_i][_qp], _test[_i][_qp], _q_point[_qp]);
}

template <class G>
RankTwoTensor
UpdatedLagrangianStressDivergenceBase<G>::gradTrial(unsigned int component)
{
  // F-bar stabilization is handled explicitly in computeQpJacobianDisplacement via the stored
  // partial derivatives _d_F_stab_d_F_ust and _d_F_stab_d_F_avg, so gradTrial always returns
  // the unstabilized spatial gradient.
  return gradTrialUnstabilized(component);
}

template <class G>
RankTwoTensor
UpdatedLagrangianStressDivergenceBase<G>::gradTrialUnstabilized(unsigned int component)
{
  // Without F-bar stabilization, simply return the gradient of the trial functions
  return G::gradOp(component, _grad_phi[_j][_qp], _phi[_j][_qp], _q_point[_qp]);
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::precalculateJacobianDisplacement(unsigned int component)
{
  // For updated Lagrangian, the averaging is taken on the reference frame. If large kinematics is
  // used, the averaged gradients should be pushed forward to the current frame.
  for (auto j : make_range(_phi.size()))
  {
    _avg_grad_trial[component][j] = StabilizationUtils::elementAverage(
        [this, component, j](unsigned int qp)
        {
          return G::gradOp(
              component, _grad_phi_undisplaced[j][qp], _phi[j][qp], _q_point_undisplaced[qp]);
        },
        _JxW_undisplaced,
        _coord_undisplaced);
    if (_large_kinematics)
      // Push forward to the current frame.
      // The average deformation gradient is the same at all qps.
      _avg_grad_trial[component][j] *= _F_avg[0].inverse();
  }
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::precalculateJacobian()
{
  LagrangianStressDivergenceBase::precalculateJacobian();
  precalculateJacobianCaches(_alpha);
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::precalculateOffDiagJacobian(unsigned int jvar)
{
  LagrangianStressDivergenceBase::precalculateOffDiagJacobian(jvar);

  // Non-displacement couplings go through computeQpJacobianTemperature and need no caches
  for (const auto beta : make_range(_ndisp))
    if (jvar == _disp_nums[beta])
      precalculateJacobianCaches(beta);
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::jacobianSetup()
{
  LagrangianStressDivergenceBase::jacobianSetup();

  // Element pointers only identify an element uniquely within a single Jacobian evaluation, so
  // the test side cache must be invalidated at the start of each one.
  _jac_cache_elem = nullptr;
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::precalculateJacobianCaches(unsigned int beta)
{
  // The rank-four chain and the test gradients depend on neither the trial component nor the
  // test component, so they are rebuilt only when the element changes rather than on each of
  // the per-beta calls that precede the displacement blocks of one element.
  if (_jac_cache_elem != _current_elem)
  {
    precalculateJacobianTestFactors();
    _jac_cache_elem = _current_elem;
  }

  const auto n_qp = _qrule->n_points();
  _jac_trial_local.resize(_phi.size());
  if (_stabilize_strain)
    _jac_trial_avg.resize(_phi.size());

  for (const auto j : index_range(_jac_trial_local))
  {
    _jac_trial_local[j].resize(n_qp);
    if (_stabilize_strain)
      _jac_trial_avg[j].resize(n_qp);

    for (const auto qp : make_range(n_qp))
    {
      // Pull the spatial trial gradient back through the literal n+1 deformation gradient
      const auto grad_trial = G::gradOp(beta, _grad_phi[j][qp], _phi[j][qp], _q_point[qp]);
      _jac_trial_local[j][qp] = _large_kinematics ? grad_trial * _F_actual[qp] : grad_trial;

      // _avg_grad_trial holds avg(gradTrial_reference) * F_avg^{-1}; multiply by F_avg to
      // recover the reference frame averaged gradient
      if (_stabilize_strain)
        _jac_trial_avg[j][qp] =
            _large_kinematics ? _avg_grad_trial[beta][j] * _F_avg[qp] : _avg_grad_trial[beta][j];
    }
  }
}

template <class G>
void
UpdatedLagrangianStressDivergenceBase<G>::precalculateJacobianTestFactors()
{
  const auto n_qp = _qrule->n_points();

  _jac_test_local.resize(_test.size());
  if (_stabilize_strain)
    _jac_test_avg.resize(_test.size());
  for (const auto i : index_range(_jac_test_local))
  {
    _jac_test_local[i].resize(n_qp);
    if (_stabilize_strain)
      _jac_test_avg[i].resize(n_qp);
  }

  for (const auto qp : make_range(n_qp))
  {
    // delta_dL = (C D S_ust A) delta_grad_u_local + (C D S_avg A) delta_grad_u_avg, so compose
    // the chain and major-transpose it, letting the test gradient contract from the left:
    // grad_test_ij K_ijkl = (K^MT kl_ij grad_test_ij).
    const RankFourTensor cd = _material_jacobian[qp] * _d_deformation_gradient_increment_d_F[qp];
    const RankFourTensor kt_local =
        (cd * _d_F_stab_d_F_ust[qp] * _d_F_d_grad_u[qp]).transposeMajor();
    const RankFourTensor kt_avg =
        _stabilize_strain ? (cd * _d_F_stab_d_F_avg[qp] * _d_F_d_grad_u[qp]).transposeMajor()
                          : RankFourTensor();

    for (const auto i : index_range(_jac_test_local))
    {
      const auto grad_test = G::gradOp(_alpha, _grad_test[i][qp], _test[i][qp], _q_point[qp]);
      _jac_test_local[i][qp] = kt_local * grad_test;
      if (_stabilize_strain)
        _jac_test_avg[i][qp] = kt_avg * grad_test;
    }
  }
}

template <class G>
Real
UpdatedLagrangianStressDivergenceBase<G>::computeQpResidual()
{
  return gradTest(_alpha).doubleContraction(_stress[_qp]);
}

template <class G>
Real
UpdatedLagrangianStressDivergenceBase<G>::computeQpJacobianDisplacement(unsigned int alpha,
                                                                        unsigned int beta)
{
  //           J^{alpha beta} = J^{alpha beta}_material + J^{alpha beta}_geometric
  //  J^{alpha beta}_material = phi^alpha : T : d(dL)/d(grad u) * grad_trial
  // J^{alpha beta}_geometric = sigma_{ij} (phi^alpha_{k, k} psi^beta_{i, j} -
  //                                        phi^alpha_{k, j} psi^beta_{i, k})
  mooseAssert(alpha == _alpha,
              "The cached test side factors are built for this kernel's own component");

  // The material jacobian, from the factors precalculateJacobianCaches built for this element.
  // The local term carries delta(F_ust) and the averaged term the non-local F-bar contribution.
  Real J = _jac_test_local[_i][_qp].doubleContraction(_jac_trial_local[_j][_qp]);
  if (_stabilize_strain)
    J += _jac_test_avg[_i][_qp].doubleContraction(_jac_trial_avg[_j][_qp]);

  // The geometric jacobian (no F-bar stabilization in this term)
  if (_large_kinematics)
  {
    const auto grad_test = gradTest(alpha);
    const auto grad_trial = gradTrialUnstabilized(beta);
    J += _stress[_qp].doubleContraction(grad_test) * grad_trial.trace() -
         _stress[_qp].doubleContraction(grad_test * grad_trial);
  }

  return J;
}

template <class G>
Real
UpdatedLagrangianStressDivergenceBase<G>::computeQpJacobianTemperature(unsigned int cvar)
{
  // Multiple eigenstrains may depend on the same coupled var
  RankTwoTensor total_deigen;
  for (const auto deigen_darg : _deigenstrain_dargs[cvar])
    total_deigen += (*deigen_darg)[_qp];

  RankFourTensor C = _material_jacobian[_qp];
  RankFourTensor Csym = 0.5 * (C + C.transposeMajor().transposeIj().transposeMajor());

  return -(Csym * total_deigen).doubleContraction(gradTest(_alpha)) * _temperature->phi()[_j][_qp];
}

template class UpdatedLagrangianStressDivergenceBase<GradientOperatorCartesian>;
