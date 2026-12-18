//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#include "RankTwoTensorImplementation.h"

template <>
void
RankTwoTensor::printReal(std::ostream & stm) const
{
  this->print(stm);
}

template <>
void
ADRankTwoTensor::printReal(std::ostream & stm) const
{
  const ADRankTwoTensor & a = *this;
  for (const auto i : make_range(N))
  {
    for (const auto j : make_range(N))
      stm << std::setw(15) << a(i, j).value() << ' ';
    stm << std::endl;
  }
}

template <>
void
ADRankTwoTensor::printADReal(unsigned int nDual, std::ostream & stm) const
{
  const ADRankTwoTensor & a = *this;
  for (const auto i : make_range(N))
  {
    for (const auto j : make_range(N))
    {
      stm << std::setw(15) << a(i, j).value() << " {";
      for (const auto k : make_range(nDual))
        stm << std::setw(5) << a(i, j).derivatives()[k] << ' ';
      stm << " }";
    }
    stm << std::endl;
  }
}

template <>
void
RankTwoTensor::syev(const char * calculation_type,
                    std::vector<Real> & eigvals,
                    std::vector<Real> & a) const
{
  eigvals.resize(N);
  a.resize(N * N);

  // prepare data for the LAPACKsyev_ routine (which comes from petscblaslapack.h)
  PetscBLASInt nd = N;
  PetscBLASInt lwork = 66 * nd;
  PetscBLASInt info;
  std::vector<PetscScalar> work(lwork);

  for (const auto i : make_range(N))
    for (const auto j : make_range(N))
      // a is destroyed by dsyev, and if calculation_type == "V" then eigenvectors are placed
      // there Note the explicit symmeterisation
      a[i * N + j] = 0.5 * (this->operator()(i, j) + this->operator()(j, i));

  // compute the eigenvalues only (if calculation_type == "N"),
  // or both the eigenvalues and eigenvectors (if calculation_type == "V")
  // assume upper triangle of a is stored (second "U")
  LAPACKsyev_(calculation_type, "U", &nd, &a[0], &nd, &eigvals[0], &work[0], &lwork, &info);

  if (info != 0)
    mooseException(
        "In computing the eigenvalues and eigenvectors for the symmetric rank-2 tensor (",
        Moose::stringify(a),
        "), the PETSC LAPACK syev routine returned error code ",
        info);
}

template <>
void
RankTwoTensor::symmetricEigenvalues(std::vector<Real> & eigvals) const
{
  std::vector<Real> a;
  syev("N", eigvals, a);
}

template <>
void
RankTwoTensor::symmetricEigenvaluesEigenvectors(std::vector<Real> & eigvals,
                                                RankTwoTensor & eigvecs) const
{
  std::vector<Real> a;
  syev("V", eigvals, a);

  for (const auto i : make_range(N))
    for (const auto j : make_range(N))
      eigvecs(j, i) = a[i * N + j];
}

template <>
void
ADRankTwoTensor::symmetricEigenvaluesEigenvectors(std::vector<ADReal> & eigvals,
                                                  ADRankTwoTensor & eigvecs) const
{
  // Eigenvalues lambda_i and eigenvectors q_i of the value of the symmetric part A of this tensor,
  // with the first-order perturbation derivatives
  //   dlambda_i = q_i^T dA q_i,  dq_i = sum_{j != i} q_j (q_j^T dA q_i) / (lambda_i - lambda_j).
  // Eigenvectors that share an eigenvalue are not differentiable with respect to each other, so
  // the pairs (i, j) with lambda_i == lambda_j (to the tolerance below) are left out of dq_i.
  std::vector<Real> lambda;
  RankTwoTensor Q;
  MetaPhysicL::raw_value(*this).symmetricEigenvaluesEigenvectors(lambda, Q);

  // Q^T A Q: value diag(lambda), derivative Q^T dA Q
  const ADRankTwoTensor A_Q = Q.transpose() * (0.5 * (*this + this->transpose())) * Q;

  // Relative gap below which two eigenvalues count as equal and the coupling of their eigenvectors
  // is left out. The computed eigenvectors are accurate to about machine epsilon * |A| / gap, i.e.
  // to about 2e-4 at this tolerance, so the derivatives kept just above it are still accurate,
  // while a larger tolerance would drop them altogether.
  const Real repeated_tol =
      libMesh::TOLERANCE * libMesh::TOLERANCE *
      std::max({std::abs(lambda[0]), std::abs(lambda[1]), std::abs(lambda[2])});

  eigvals.resize(N);
  eigvecs = Q;
  for (const auto i : make_range(N))
  {
    eigvals[i] = A_Q(i, i);
    eigvals[i].value() = lambda[i];
    for (const auto j : make_range(N))
      if (j != i && std::abs(lambda[i] - lambda[j]) > repeated_tol)
      {
        // Q diagonalizes the value of A, so the value of A_Q(j, i) is zero up to a roundoff of
        // about machine epsilon * |A|. Subtracting it gives c a zero value, which keeps the
        // eigenvector values those of Q, and the derivative
        //   (q_j^T dA q_i) / (lambda_i - lambda_j).
        mooseAssert(std::abs(MetaPhysicL::raw_value(A_Q(j, i))) <= repeated_tol,
                    "The eigenvectors do not diagonalize the tensor to the eigenvalue tolerance");
        const ADReal c = (A_Q(j, i) - MetaPhysicL::raw_value(A_Q(j, i))) / (lambda[i] - lambda[j]);
        for (const auto r : make_range(N))
          eigvecs(r, i) += Q(r, j) * c;
      }
  }
}

template <>
void
RankTwoTensor::getRUDecompositionRotation(RankTwoTensor & rot) const
{
  const RankTwoTensor & a = *this;
  RankTwoTensor c, diag, evec;
  PetscScalar cmat[N][N], work[10];
  PetscReal w[N];

  // prepare data for the LAPACKsyev_ routine (which comes from petscblaslapack.h)
  PetscBLASInt nd = N, lwork = 10, info;

  c = a.transpose() * a;

  for (const auto i : make_range(N))
    for (const auto j : make_range(N))
      cmat[i][j] = c(i, j);

  LAPACKsyev_("V", "U", &nd, &cmat[0][0], &nd, w, work, &lwork, &info);

  if (info != 0)
    mooseException(
        "In computing the eigenvalues and eigenvectors of a symmetric rank-2 tensor, the "
        "PETSC LAPACK syev routine returned error code ",
        info);

  diag.zero();

  for (const auto i : make_range(N))
    diag(i, i) = std::sqrt(w[i]);

  for (const auto i : make_range(N))
    for (const auto j : make_range(N))
      evec(i, j) = cmat[i][j];

  rot = a * (evec.transpose() * diag * evec).inverse();
}
