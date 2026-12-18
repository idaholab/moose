//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MooseArray.h"
#include "MooseTypes.h"
#include "MooseVariableDataBase.h"
#include "Conversion.h"

#include "libmesh/tensor_tools.h"
#include "libmesh/vector_value.h"
#include "libmesh/tensor_value.h"
#include "libmesh/type_n_tensor.h"
#include "libmesh/enum_fe_family.h"
#include "libmesh/fe_type.h"
#include "ADUtils.h"

#include <functional>
#include <vector>

namespace libMesh
{
class QBase;
class DofMap;
template <typename>
class DenseVector;
}

using libMesh::DenseVector;
using libMesh::DofMap;
using libMesh::QBase;

class TimeIntegrator;
class Assembly;
class SubProblem;
template <typename>
class MooseVariableFE;
class SystemBase;

template <typename OutputType>
class MooseVariableData : public MooseVariableDataBase<OutputType>
{
public:
  // type for gradient, second and divergence of template class OutputType
  using typename MooseVariableDataBase<OutputType>::OutputGradient;
  using typename MooseVariableDataBase<OutputType>::OutputSecond;
  using typename MooseVariableDataBase<OutputType>::OutputDivergence;

  // shortcut for types storing values on quadrature points
  using typename MooseVariableDataBase<OutputType>::FieldVariableValue;
  using typename MooseVariableDataBase<OutputType>::FieldVariableGradient;
  typedef MooseArray<OutputSecond> FieldVariableSecond;
  typedef MooseArray<OutputType> FieldVariableCurl;
  typedef MooseArray<OutputDivergence> FieldVariableDivergence;

  // shape function type for the template class OutputType
  typedef typename Moose::ShapeType<OutputType>::type OutputShape;

  // type for gradient, second and divergence of shape functions of template class OutputType
  typedef typename libMesh::TensorTools::IncrementRank<OutputShape>::type OutputShapeGradient;
  typedef typename libMesh::TensorTools::IncrementRank<OutputShapeGradient>::type OutputShapeSecond;
  typedef typename libMesh::TensorTools::DecrementRank<OutputShape>::type OutputShapeDivergence;

  // shortcut for types storing shape function values on quadrature points
  typedef MooseArray<std::vector<OutputShape>> FieldVariablePhiValue;
  typedef MooseArray<std::vector<OutputShapeGradient>> FieldVariablePhiGradient;
  typedef MooseArray<std::vector<OutputShapeSecond>> FieldVariablePhiSecond;
  typedef MooseArray<std::vector<OutputShape>> FieldVariablePhiCurl;
  typedef MooseArray<std::vector<OutputShapeDivergence>> FieldVariablePhiDivergence;

  // shortcut for types storing test function values on quadrature points
  // Note: here we assume the types are the same as of shape functions.
  typedef MooseArray<std::vector<OutputShape>> FieldVariableTestValue;
  typedef MooseArray<std::vector<OutputShapeGradient>> FieldVariableTestGradient;
  typedef MooseArray<std::vector<OutputShapeSecond>> FieldVariableTestSecond;
  typedef MooseArray<std::vector<OutputShape>> FieldVariableTestCurl;
  typedef MooseArray<std::vector<OutputShapeDivergence>> FieldVariableTestDivergence;

  // DoF value type for the template class OutputType
  using typename MooseVariableDataBase<OutputType>::DofValue;
  using typename MooseVariableDataBase<OutputType>::DofValues;
  using typename MooseVariableDataBase<OutputType>::ADDofValue;
  using typename MooseVariableDataBase<OutputType>::ADDofValues;

  MooseVariableData(const MooseVariableFE<OutputType> & var,
                    SystemBase & sys,
                    THREAD_ID tid,
                    Moose::ElementType element_type,
                    const QBase * const & qrule_in,
                    const QBase * const & qrule_face_in,
                    const Node * const & node,
                    const Elem * const & elem);

  /**
   * Returns whether this data structure needs automatic differentiation calculations
   */
  bool needsAD() const { return _need_ad; }

  /**
   * Set the geometry type before calculating variables values
   * @param gm_type The type type of geometry; either Volume or Face
   */
  void setGeometry(Moose::GeometryType gm_type);

  //////////////// Heavy lifting computational routines //////////////////////////////

  /**
   * compute the variable values
   */
  void computeValues();

  /**
   * compute the values for const monomial variables
   */
  void computeConstantMonomialValues();

  /**
   * compute AD things
   */
  template <bool constant_monomial>
  void computeAD(const unsigned int num_dofs, const unsigned int nqp);

  /**
   * compute nodal things
   */
  void computeNodalValues();

  ///////////////////////////// Shape functions /////////////////////////////////////

  /**
   * phi getter
   */
  const FieldVariablePhiValue & phi() const { return *_phi; }

  /**
   * phi_face getter
   */
  const FieldVariablePhiValue & phiFace() const { return *_phi_face; }

  /**
   * grad_phi getter
   */
  const FieldVariablePhiGradient & gradPhi() const { return *_grad_phi; }

  /**
   * mapped_grad_phi getter
   */
  const MappedArrayVariablePhiGradient & arrayGradPhi() const
  {
    mooseAssert(var().fieldType() == Moose::VarFieldType::VAR_FIELD_ARRAY, "Not an array variable");
    return _mapped_grad_phi;
  }

  /**
   * grad_phi_face getter
   */
  const FieldVariablePhiGradient & gradPhiFace() const { return *_grad_phi_face; }

  /**
   * mapped_grad_phi_face getter
   */
  const MappedArrayVariablePhiGradient & arrayGradPhiFace() const
  {
    mooseAssert(var().fieldType() == Moose::VarFieldType::VAR_FIELD_ARRAY, "Not an array variable");
    return _mapped_grad_phi_face;
  }

  /**
   * second_phi getter
   */
  const FieldVariablePhiSecond & secondPhi() const;

  /**
   * second_phi_face getter
   */
  const FieldVariablePhiSecond & secondPhiFace() const;

  /**
   * curl_phi getter
   */
  const FieldVariablePhiCurl & curlPhi() const;

  /**
   * curl_phi_face getter
   */
  const FieldVariablePhiCurl & curlPhiFace() const;

  /**
   * divergence_phi getter
   */
  const FieldVariablePhiDivergence & divPhi() const;

  /**
   * divergence_phi_face getter
   */
  const FieldVariablePhiDivergence & divPhiFace() const;

  /**
   * ad_grad_phi getter
   */
  const ADTemplateVariablePhiGradient<OutputShape> & adGradPhi() const;

  /**
   * ad_grad_phi_face getter
   */
  const ADTemplateVariablePhiGradient<OutputShape> & adGradPhiFace() const;

  /**
   * AD shape function values, curls and divergences of a vector variable, which carry the
   * displacement derivatives of the Piola maps of H(curl) and H(div) families on displaced meshes
   */
  const ADVectorVariablePhiValue & adVectorPhi() const;
  const ADVectorVariablePhiValue & adVectorPhiFace() const;
  const ADVectorVariablePhiCurl & adCurlPhi() const;
  const ADVectorVariablePhiCurl & adCurlPhiFace() const;
  const ADVectorVariablePhiDivergence & adDivPhi() const;
  const ADVectorVariablePhiDivergence & adDivPhiFace() const;

  /**
   * Return phi size
   */
  std::size_t phiSize() const { return _phi->size(); }

  /**
   * Return phiFace size
   */
  std::size_t phiFaceSize() const { return _phi_face->size(); }

  /**
   * Whether or not this variable is computing any second derivatives.
   */
  bool usesSecondPhi() const
  {
    return _need_second || _need_second_old || _need_second_older || _need_second_previous_nl;
  }

  /**
   * Whether or not this variable is computing the curl
   */
  bool computingCurl() const { return _need_curl || _need_curl_old; }

  /**
   * Whether or not this variable is computing the divergence
   */
  bool computingDiv() const { return _need_div || _need_div_old; }

  //////////////////////////////// Nodal stuff ///////////////////////////////////////////

  bool isNodal() const override { return _is_nodal; }
  bool hasDoFsOnNodes() const override { return _continuity != libMesh::DISCONTINUOUS; }
  libMesh::FEContinuity getContinuity() const override { return _continuity; };
  const Node * const & node() const { return _node; }
  const dof_id_type & nodalDofIndex() const { return _nodal_dof_index; }
  bool isNodalDefined() const { return _has_dof_indices; }

  /**
   * The current element
   */
  const Elem * const & currentElem() const { return _elem; }

  /**
   * The current side
   */
  const unsigned int & currentSide() const { return _current_side; }

  /**
   * prepare the initial condition
   */
  void prepareIC();

  //////////////////////////////////// Solution getters /////////////////////////////////////

  /**
   * Local time derivative of solution gradient getter
   */
  const FieldVariableGradient & gradSlnDot() const;

  /**
   * Local second time derivative of solution gradient getter
   */
  const FieldVariableGradient & gradSlnDotDot() const;

  /**
   * Local solution second spatial derivative getter
   * @param state The state of the simulation: current, old, older, previous nl
   */
  const FieldVariableSecond & secondSln(Moose::SolutionState state) const;

  /**
   * Local solution curl getter
   * @param state The state of the simulation: current, old, older
   */
  const FieldVariableCurl & curlSln(Moose::SolutionState state) const;

  /**
   * Local solution divergence getter
   * @param state The state of the simulation: current, old, older
   */
  const FieldVariableDivergence & divSln(Moose::SolutionState state) const;

  const ADTemplateVariableValue<OutputType> & adSln() const
  {
    _need_ad = _need_ad_volume = _need_ad_u = true;
    requestADVectorPhi();
    return _ad_u;
  }

  const ADTemplateVariableGradient<OutputType> & adGradSln() const
  {
    _need_ad = _need_ad_volume = _need_ad_grad_u = true;
    needADGradPhi();
    return _ad_grad_u;
  }

  /**
   * Solution getter for objects that only ever evaluate on element faces, such as AD
   * integrated BCs. Identical to adSln() except that it does not request AD on element
   * interiors, where such an object never reads the result.
   */
  const ADTemplateVariableValue<OutputType> & adSlnFace() const
  {
    _need_ad = _need_ad_u = true;
    requestADVectorPhi();
    return _ad_u;
  }

  /**
   * Face counterpart of adGradSln(); see adSlnFace(). Objects evaluating on element faces must use
   * this accessor: on a face, the AD gradient is only computed when it was requested here.
   */
  const ADTemplateVariableGradient<OutputType> & adGradSlnFace() const
  {
    _need_ad = _need_ad_grad_u = _need_ad_grad_u_face = true;
    needADGradPhiFace();
    return _ad_grad_u;
  }

  /**
   * Volume-only: on element faces the AD gradient time derivative is not computed, because it
   * would require the AD face shape function gradients, and the returned array is left empty
   */
  const ADTemplateVariableGradient<OutputType> & adGradSlnDot() const
  {
    _need_ad = _need_ad_volume = _need_ad_grad_u_dot = true;
    needADGradPhi();

    if (!_time_integrator)
      // If we don't have a time integrator (this will be the case for variables that are a part of
      // the AuxiliarySystem) then we have no way to calculate _ad_grad_u_dot and we are just going
      // to copy the values from _grad_u_dot. Of course in order to be able to do that we need to
      // calculate _grad_u_dot
      _need_grad_dot = true;

    return _ad_grad_u_dot;
  }

  const ADTemplateVariableSecond<OutputType> & adSecondSln() const
  {
    _need_ad = _need_ad_volume = _need_ad_second_u = true;
    secondPhi();
    secondPhiFace();
    return _ad_second_u;
  }

  const ADTemplateVariableValue<OutputType> & adUDot() const;

  const ADTemplateVariableValue<OutputType> & adUDotDot() const;

  const FieldVariableValue & uDot() const;

  const FieldVariableValue & uDotDot() const;

  const FieldVariableValue & uDotOld() const;

  const FieldVariableValue & uDotDotOld() const;

  const VariableValue & duDotDu() const
  {
    _need_du_dot_du = true;
    return _du_dot_du;
  }

  const VariableValue & duDotDotDu() const
  {
    _need_du_dotdot_du = true;
    return _du_dotdot_du;
  }

  const ADTemplateVariableCurl<OutputType> & adCurlSln() const;
  const ADTemplateVariableDivergence<OutputType> & adDivSln() const;

  ///////////////////////// Nodal value getters ///////////////////////////////////////////

  const OutputType & nodalValueDot() const;
  const OutputType & nodalValueDotDot() const;
  const OutputType & nodalValueDotOld() const;
  const OutputType & nodalValueDotDotOld() const;
  const OutputType & nodalValueDuDotDu() const;
  const OutputType & nodalValueDuDotDotDu() const;

  const typename Moose::ADType<OutputType>::type & adNodalValue() const;

  /**
   * Set local DOF values and evaluate the values on quadrature points
   */
  void setDofValues(const DenseVector<DofValue> & values);

  ///@{
  /**
   * dof value setters
   */
  void setDofValue(const DofValue & value, unsigned int index);
  ///@}

  /**
   * Write a nodal value to the passed-in solution vector
   */
  void insertNodalValue(libMesh::NumericVector<libMesh::Number> & residual, const DofValue & v);
  DofValue getNodalValue(const Node & node, Moose::SolutionState state) const;
  DofValue
  getElementalValue(const Elem * elem, Moose::SolutionState state, unsigned int idx = 0) const;

  ///////////////////////////// dof indices ///////////////////////////////////////////////

  void getDofIndices(const Elem * elem, std::vector<dof_id_type> & dof_indices) const;
  const std::vector<dof_id_type> & dofIndices() const { return _dof_indices; }
  unsigned int numberOfDofs() const { return _dof_indices.size(); }
  void clearDofIndices() { _dof_indices.clear(); }

  /**
   * Get the dof indices corresponding to the current element
   */
  void prepare();

  /**
   * Prepare degrees of freedom for the current node
   */
  void reinitNode();

  /**
   * Prepare dof indices and solution values for elemental auxiliary variables
   */
  void reinitAux();

  /**
   * Set _dof_indices to the degrees of freedom existing on the passed-in nodes
   * @param nodes The nodes to grab the degrees of freedom for
   */
  void reinitNodes(const std::vector<dof_id_type> & nodes);

  /**
   * Add passed in local DOF values to a solution vector
   */
  void addSolution(libMesh::NumericVector<libMesh::Number> & sol,
                   const DenseVector<libMesh::Number> & v) const;

  /////////////////////////// DoF value getters /////////////////////////////////////

  const DofValues & dofValuesDot() const;
  const DofValues & dofValuesDotOld() const;
  const DofValues & dofValuesDotDot() const;
  const DofValues & dofValuesDotDotOld() const;
  const MooseArray<libMesh::Number> & dofValuesDuDotDu() const;
  const MooseArray<libMesh::Number> & dofValuesDuDotDotDu() const;

  /**
   * Return the AD dof values
   */
  const ADDofValues & adDofValues() const;

  /**
   * Return the AD time derivative values of degrees of freedom
   */
  const ADDofValues & adDofValuesDot() const;

  /////////////////////////////// Increment stuff ///////////////////////////////////////

  /**
   * Increment getter
   * @return The increment
   */
  const FieldVariableValue & increment() const { return _increment; }

  /**
   * Compute and store incremental change in solution at QPs based on increment_vec
   */
  void computeIncrementAtQps(const libMesh::NumericVector<libMesh::Number> & increment_vec);

  /**
   * Compute and store incremental change at the current node based on increment_vec
   */
  void computeIncrementAtNode(const libMesh::NumericVector<libMesh::Number> & increment_vec);

private:
  /// Error unless this is the element data of a vector variable
  void checkADVectorPhi() const;

  /// Whether this is the element data of a vector variable on a displaced mesh whose AD shape
  /// function values carry displacement derivatives, which is the case for Piola-mapped families
  bool needsADVectorPhi() const;
  /// Same as needsADVectorPhi() for the curls: NEDELEC_ONE and the H1 vector families
  bool needsADCurlPhi() const;
  /// Same as needsADVectorPhi() for the divergences: the Raviart-Thomas and H1 vector families
  bool needsADDivPhi() const;
  /// Whether this is the element data of a vector variable on a displaced mesh
  bool isDisplacedVectorElementData() const;

  /// Request the AD shape function values when needsADVectorPhi()
  void requestADVectorPhi() const;

  /**
   * Helper method for assigning the _ad_dof_* arrays
   */
  void fetchADDofValues();

  /**
   * Helper method for assigning nodal values from their corresponding solution values (dof
   * values as they're referred to here in this class). This method is only truly meaningful
   * for nodal basis families
   */
  void assignADNodalValue();

  /**
   * Internal method for computeValues() and computeConstantMonomialValues()
   *
   * Monomial is a template parameter so that we get compile time optimization
   * for constant monomial vs non-constant monomial
   */
  template <bool constant_monomial>
  void computeValuesInternal();

  template <bool constant_monomial,
            typename DestinationType,
            typename ShapeType,
            typename DofValuesType>
  void fill(DestinationType & dest,
            const ShapeType & phi,
            const DofValuesType & dof_values,
            unsigned int nqp,
            std::size_t num_shapes);

  /// Calls fill() with AD vector shape data for vector variables; a no-op for other variables,
  /// which have no AD vector shape data
  template <bool constant_monomial,
            typename DestinationType,
            typename ShapeType,
            typename DofValuesType>
  void fillADVector(DestinationType & dest,
                    const ShapeType * ad_phi,
                    const DofValuesType & dof_values,
                    unsigned int nqp,
                    std::size_t num_shapes);

  /// Ask the assembly to compute the AD face shape function gradients, which this variable's AD
  /// face gradients are built from and adGradPhiFace() returns
  void needADGradPhiFace() const;

  /// Ask the assembly to compute the AD element shape function gradients, which this variable's AD
  /// gradients are built from and adGradPhi() returns
  void needADGradPhi() const;

  /// A const reference to the owning MooseVariableFE object
  const MooseVariableFE<OutputType> & _var;

  const libMesh::FEType & _fe_type;

  const unsigned int _var_num;

  const Assembly & _assembly;

  /// The element type this object is storing data for. This is either Element, Neighbor, or Lower
  Moose::ElementType _element_type;

  /// if variable is nodal
  bool _is_nodal;

  /// The dof index for the current node
  dof_id_type _nodal_dof_index;

  /// Continuity type of the variable
  libMesh::FEContinuity _continuity;

  /// Increment in the variable used in dampers
  FieldVariableValue _increment;

  /// AD nodal value
  typename Moose::ADType<OutputType>::type _ad_nodal_value;

  /// A zero AD variable
  ADReal _ad_zero;

  /// SolutionState second_u flags
  mutable bool _need_second = false;
  mutable bool _need_second_old = false;
  mutable bool _need_second_older = false;
  mutable bool _need_second_previous_nl = false;

  /// curl flags
  mutable bool _need_curl = false;
  mutable bool _need_curl_old = false;
  mutable bool _need_curl_older = false;

  /// divergence flags
  mutable bool _need_div = false;
  mutable bool _need_div_old = false;
  mutable bool _need_div_older = false;

  /// AD flags
  mutable bool _need_ad = false;
  /// Whether AD is needed with the volume quadrature rule. Requests made through the
  /// face-scoped accessors do not set this, so a variable whose only AD consumers are
  /// face objects (an AD integrated BC, for instance) skips AD seeding on element interiors.
  mutable bool _need_ad_volume = false;
  mutable bool _need_ad_u = false;
  mutable bool _need_ad_grad_u = false;
  /// Whether the AD gradient is needed on element faces, i.e. requested through adGradSlnFace()
  mutable bool _need_ad_grad_u_face = false;
  mutable bool _need_ad_grad_u_dot = false;
  mutable bool _need_ad_second_u = false;
  mutable bool _need_ad_curl_u = false;
  mutable bool _need_ad_div_u = false;
  mutable bool _need_ad_u_dot = false;
  mutable bool _need_ad_u_dotdot = false;

  bool _has_dof_indices;

  /// grad_u dots
  FieldVariableGradient _grad_u_dot;
  FieldVariableGradient _grad_u_dotdot;

  /// second_u
  FieldVariableSecond _second_u;
  FieldVariableSecond _second_u_old;
  FieldVariableSecond _second_u_older;
  FieldVariableSecond _second_u_previous_nl;

  /// curl_u
  FieldVariableCurl _curl_u;
  FieldVariableCurl _curl_u_old;
  FieldVariableCurl _curl_u_older;

  /// divergence_u
  FieldVariableDivergence _div_u;
  FieldVariableDivergence _div_u_old;
  FieldVariableDivergence _div_u_older;

  /// AD u
  ADTemplateVariableValue<OutputType> _ad_u;
  ADTemplateVariableGradient<OutputType> _ad_grad_u;
  ADTemplateVariableSecond<OutputType> _ad_second_u;
  ADDofValues _ad_dof_values;
  ADDofValues _ad_dofs_dot;
  MooseArray<ADRealEigenVector> _ad_dofs_dot_eigen;
  ADDofValues _ad_dofs_dotdot;
  MooseArray<ADRealEigenVector> _ad_dofs_dotdot_eigen;
  ADTemplateVariableValue<OutputType> _ad_u_dot;
  ADTemplateVariableValue<OutputType> _ad_u_dotdot;
  ADTemplateVariableGradient<OutputType> _ad_grad_u_dot;
  ADTemplateVariableCurl<OutputType> _ad_curl_u;
  ADTemplateVariableDivergence<OutputType> _ad_div_u;

  // time derivatives

  /// u_dot (time derivative)
  FieldVariableValue _u_dot;

  /// u_dotdot (second time derivative)
  FieldVariableValue _u_dotdot;

  /// u_dot_old (time derivative)
  FieldVariableValue _u_dot_old;

  /// u_dotdot_old (second time derivative)
  FieldVariableValue _u_dotdot_old;

  /// derivative of u_dot wrt u
  VariableValue _du_dot_du;

  /// derivative of u_dotdot wrt u
  VariableValue _du_dotdot_du;

  /// The current qrule. This has to be a reference because the current qrule will be constantly
  /// changing. If we initialized this to point to one qrule, then in the next calculation we would
  /// be pointing to the wrong place!
  const QBase * const & _qrule;
  const QBase * const & _qrule_face;

  // Shape function values, gradients, second derivatives
  const FieldVariablePhiValue * _phi;
  const FieldVariablePhiGradient * _grad_phi;
  mutable const FieldVariablePhiSecond * _second_phi;
  mutable const FieldVariablePhiCurl * _curl_phi;
  mutable const FieldVariablePhiDivergence * _div_phi;

  // Mapped array phi
  MappedArrayVariablePhiGradient _mapped_grad_phi;
  MappedArrayVariablePhiGradient _mapped_grad_phi_face;
  MappedArrayVariablePhiGradient _mapped_grad_phi_neighbor;
  MappedArrayVariablePhiGradient _mapped_grad_phi_face_neighbor;

  // Values, gradients and second derivatives of shape function on faces
  const FieldVariablePhiValue * _phi_face;
  const FieldVariablePhiGradient * _grad_phi_face;
  mutable const FieldVariablePhiSecond * _second_phi_face;
  mutable const FieldVariablePhiCurl * _curl_phi_face;
  mutable const FieldVariablePhiDivergence * _div_phi_face;

  const ADTemplateVariablePhiGradient<OutputShape> * _ad_grad_phi;
  const ADTemplateVariablePhiGradient<OutputShape> * _ad_grad_phi_face;

  /// AD values, curls and divergences of the shape functions of a vector variable on an element
  /// and its faces; null for other variables and until requested
  mutable const ADVectorVariablePhiValue * _ad_vector_phi = nullptr;
  mutable const ADVectorVariablePhiValue * _ad_vector_phi_face = nullptr;
  mutable const ADVectorVariablePhiCurl * _ad_curl_phi = nullptr;
  mutable const ADVectorVariablePhiCurl * _ad_curl_phi_face = nullptr;
  mutable const ADVectorVariablePhiDivergence * _ad_div_phi = nullptr;
  mutable const ADVectorVariablePhiDivergence * _ad_div_phi_face = nullptr;

  const QBase * _current_qrule;
  const FieldVariablePhiValue * _current_phi;
  const FieldVariablePhiGradient * _current_grad_phi;
  const FieldVariablePhiSecond * _current_second_phi;
  const FieldVariablePhiCurl * _current_curl_phi;
  const FieldVariablePhiDivergence * _current_div_phi;
  const ADTemplateVariablePhiGradient<OutputShape> * _current_ad_grad_phi;
  const ADVectorVariablePhiValue * _current_ad_vector_phi = nullptr;
  const ADVectorVariablePhiCurl * _current_ad_curl_phi = nullptr;
  const ADVectorVariablePhiDivergence * _current_ad_div_phi = nullptr;

  // dual mortar
  const bool _use_dual;

  std::function<const typename OutputTools<OutputType>::VariablePhiValue &(const Assembly &,
                                                                           libMesh::FEType)>
      _phi_assembly_method;
  std::function<const typename OutputTools<OutputShape>::VariablePhiValue &(const Assembly &,
                                                                            libMesh::FEType)>
      _phi_face_assembly_method;

  std::function<const typename OutputTools<OutputShape>::VariablePhiGradient &(const Assembly &,
                                                                               libMesh::FEType)>
      _grad_phi_assembly_method;
  std::function<const typename OutputTools<OutputShape>::VariablePhiGradient &(const Assembly &,
                                                                               libMesh::FEType)>
      _grad_phi_face_assembly_method;

  std::function<const typename OutputTools<OutputShape>::VariablePhiSecond &(const Assembly &,
                                                                             libMesh::FEType)>
      _second_phi_assembly_method;
  std::function<const typename OutputTools<OutputShape>::VariablePhiSecond &(const Assembly &,
                                                                             libMesh::FEType)>
      _second_phi_face_assembly_method;

  std::function<const typename OutputTools<OutputShape>::VariablePhiCurl &(const Assembly &,
                                                                           libMesh::FEType)>
      _curl_phi_assembly_method;
  std::function<const typename OutputTools<OutputShape>::VariablePhiCurl &(const Assembly &,
                                                                           libMesh::FEType)>
      _curl_phi_face_assembly_method;

  std::function<const typename OutputTools<OutputShape>::VariablePhiDivergence &(const Assembly &,
                                                                                 libMesh::FEType)>
      _div_phi_assembly_method;

  std::function<const typename OutputTools<OutputShape>::VariablePhiDivergence &(const Assembly &,
                                                                                 libMesh::FEType)>
      _div_phi_face_assembly_method;

  std::function<const ADTemplateVariablePhiGradient<OutputShape> &(const Assembly &,
                                                                   libMesh::FEType)>
      _ad_grad_phi_assembly_method;
  std::function<const ADTemplateVariablePhiGradient<OutputShape> &(const Assembly &,
                                                                   libMesh::FEType)>
      _ad_grad_phi_face_assembly_method;

  /// Pointer to time integrator
  const TimeIntegrator * _time_integrator;

  /// The current node. This has to be a reference because the current node will be constantly
  /// changing. If we initialized this to point to one node, then in the next calculation we would
  /// be pointing to the wrong place!
  const Node * const & _node;

  /// The current elem. This has to be a reference because the current elem will be constantly
  /// changing. If we initialized this to point to one elem, then in the next calculation we would
  /// be pointing to the wrong place!
  const Elem * const & _elem;

  /// Whether this variable is being calculated on a displaced system
  const bool _displaced;

  /// The current element side
  const unsigned int & _current_side;

  /// A dummy ADReal variable
  ADReal _ad_real_dummy = 0;

  using MooseVariableDataBase<OutputType>::var;
  using MooseVariableDataBase<OutputType>::_sys;
  using MooseVariableDataBase<OutputType>::_subproblem;
  using MooseVariableDataBase<OutputType>::_need_vector_tag_dof_u;
  using MooseVariableDataBase<OutputType>::_need_matrix_tag_dof_u;
  using MooseVariableDataBase<OutputType>::_vector_tags_dof_u;
  using MooseVariableDataBase<OutputType>::_matrix_tags_dof_u;
  using MooseVariableDataBase<OutputType>::_vector_tag_u;
  using MooseVariableDataBase<OutputType>::_need_vector_tag_u;
  using MooseVariableDataBase<OutputType>::_vector_tag_grad;
  using MooseVariableDataBase<OutputType>::_need_vector_tag_grad;
  using MooseVariableDataBase<OutputType>::_matrix_tag_u;
  using MooseVariableDataBase<OutputType>::_need_matrix_tag_u;
  using MooseVariableDataBase<OutputType>::_dof_indices;
  using MooseVariableDataBase<OutputType>::_has_dof_values;
  using MooseVariableDataBase<OutputType>::fetchDofValues;
  using MooseVariableDataBase<OutputType>::assignNodalValue;
  using MooseVariableDataBase<OutputType>::zeroSizeDofValues;
  using MooseVariableDataBase<OutputType>::_solution_tag;
  using MooseVariableDataBase<OutputType>::_old_solution_tag;
  using MooseVariableDataBase<OutputType>::_older_solution_tag;
  using MooseVariableDataBase<OutputType>::_previous_nl_solution_tag;
  using MooseVariableDataBase<OutputType>::_dof_map;
  using MooseVariableDataBase<OutputType>::_need_u_dot;
  using MooseVariableDataBase<OutputType>::_need_u_dotdot;
  using MooseVariableDataBase<OutputType>::_need_u_dot_old;
  using MooseVariableDataBase<OutputType>::_need_u_dotdot_old;
  using MooseVariableDataBase<OutputType>::_need_du_dot_du;
  using MooseVariableDataBase<OutputType>::_need_du_dotdot_du;
  using MooseVariableDataBase<OutputType>::_need_grad_dot;
  using MooseVariableDataBase<OutputType>::_need_grad_dotdot;
  using MooseVariableDataBase<OutputType>::_need_dof_values_dot;
  using MooseVariableDataBase<OutputType>::_need_dof_values_dotdot;
  using MooseVariableDataBase<OutputType>::_need_dof_values_dot_old;
  using MooseVariableDataBase<OutputType>::_need_dof_values_dotdot_old;
  using MooseVariableDataBase<OutputType>::_need_dof_du_dot_du;
  using MooseVariableDataBase<OutputType>::_need_dof_du_dotdot_du;
  using MooseVariableDataBase<OutputType>::_dof_values_dot;
  using MooseVariableDataBase<OutputType>::_dof_values_dotdot;
  using MooseVariableDataBase<OutputType>::_dof_values_dot_old;
  using MooseVariableDataBase<OutputType>::_dof_values_dotdot_old;
  using MooseVariableDataBase<OutputType>::_dof_du_dot_du;
  using MooseVariableDataBase<OutputType>::_dof_du_dotdot_du;
  using MooseVariableDataBase<OutputType>::_tid;
  using MooseVariableDataBase<OutputType>::_nodal_value_dot;
  using MooseVariableDataBase<OutputType>::_nodal_value_dotdot;
  using MooseVariableDataBase<OutputType>::_nodal_value_dot_old;
  using MooseVariableDataBase<OutputType>::_nodal_value_dotdot_old;
  using MooseVariableDataBase<OutputType>::_required_vector_tags;
  using MooseVariableDataBase<OutputType>::_count;
};

/////////////////////// General template definitions //////////////////////////////////////

template <typename OutputType>
const typename MooseVariableData<OutputType>::ADDofValues &
MooseVariableData<OutputType>::adDofValues() const
{
  _need_ad = _need_ad_volume = true;
  return _ad_dof_values;
}

template <typename OutputType>
const typename MooseVariableData<OutputType>::ADDofValues &
MooseVariableData<OutputType>::adDofValuesDot() const
{
  _need_ad = _need_ad_volume = _need_ad_u_dot = true;
  if (!_time_integrator)
    // See explanation in adUDot() body
    _need_u_dot = true;
  return _ad_dofs_dot;
}

template <typename OutputType>
const typename Moose::ADType<OutputType>::type &
MooseVariableData<OutputType>::adNodalValue() const
{
  // _ad_nodal_value is assigned by computeNodalValues(), not by the quadrature-rule path, so
  // this request carries no need for AD with the volume quadrature rule.
  _need_ad = true;
  return _ad_nodal_value;
}

template <typename OutputType>
const ADTemplateVariableValue<OutputType> &
MooseVariableData<OutputType>::adUDot() const
{
  _need_ad = _need_ad_volume = _need_ad_u_dot = true;
  requestADVectorPhi();

  if (!_time_integrator)
    // If we don't have a time integrator (this will be the case for variables that are a part of
    // the AuxiliarySystem) then we have no way to calculate _ad_u_dot and we are just going to
    // copy the values from _u_dot. Of course in order to be able to do that we need to calculate
    // _u_dot
    _need_u_dot = true;

  return _ad_u_dot;
}

template <typename OutputType>
const ADTemplateVariableValue<OutputType> &
MooseVariableData<OutputType>::adUDotDot() const
{
  // the time integrator computes the second time derivative together with the first one
  _need_ad = _need_ad_volume = _need_ad_u_dot = _need_ad_u_dotdot = true;
  requestADVectorPhi();

  // If we don't have a time integrator (this will be the case for variables that are a part
  // of the AuxiliarySystem) then we have no way to calculate _ad_u_dotdot and we are just
  // going to copy the values from _u_dotdot. Of course in order to be able to do that we need
  // to calculate _u_dotdot, and _u_dot for the first time derivative copied alongside
  if (!_time_integrator)
  {
    _need_u_dot = true;
    _need_u_dotdot = true;
  }

  return _ad_u_dotdot;
}

template <typename OutputType>
const ADTemplateVariableCurl<OutputType> &
MooseVariableData<OutputType>::adCurlSln() const
{
  _need_ad = _need_ad_volume = _need_ad_curl_u = true;
  curlPhi();
  curlPhiFace();
  if (needsADCurlPhi())
  {
    adCurlPhi();
    adCurlPhiFace();
  }
  return _ad_curl_u;
}

template <typename OutputType>
const ADTemplateVariableDivergence<OutputType> &
MooseVariableData<OutputType>::adDivSln() const
{
  _need_ad = _need_ad_volume = _need_ad_div_u = true;
  divPhi();
  divPhiFace();
  if (needsADDivPhi())
  {
    adDivPhi();
    adDivPhiFace();
  }
  return _ad_div_u;
}

template <typename OutputType>
void
MooseVariableData<OutputType>::requestADVectorPhi() const
{
  if (needsADVectorPhi())
  {
    adVectorPhi();
    adVectorPhiFace();
  }
}

template <typename OutputType>
const ADTemplateVariablePhiGradient<typename MooseVariableData<OutputType>::OutputShape> &
MooseVariableData<OutputType>::adGradPhi() const
{
  if (_element_type == Moose::ElementType::Neighbor || _element_type == Moose::ElementType::Lower)
    mooseError("Unsupported element type: ", Moose::stringify(_element_type));
  mooseAssert(_ad_grad_phi, "this should be non-null");
  needADGradPhi();
  return *_ad_grad_phi;
}

template <typename OutputType>
const ADTemplateVariablePhiGradient<typename MooseVariableData<OutputType>::OutputShape> &
MooseVariableData<OutputType>::adGradPhiFace() const
{
  if (_element_type == Moose::ElementType::Neighbor || _element_type == Moose::ElementType::Lower)
    mooseError("Unsupported element type: ", Moose::stringify(_element_type));
  mooseAssert(_ad_grad_phi_face, "this should be non-null");
  needADGradPhiFace();
  return *_ad_grad_phi_face;
}
