//* This file is part of the MOOSE framework
//* https://mooseframework.inl.gov
//*
//* All rights reserved, see COPYRIGHT for full restrictions
//* https://github.com/idaholab/moose/blob/master/COPYRIGHT
//*
//* Licensed under LGPL 2.1, please see LICENSE for details
//* https://www.gnu.org/licenses/lgpl-2.1.html

#pragma once

#include "MeshGenerator.h"
#include "MeshBaseImageSampler.h"

/**
 * Assigns subdomain IDs to the elements of a mesh in Earth-centered Earth-fixed Cartesian
 * coordinates from an image in longitude and latitude, for example to separate ocean from land.
 * The image is sampled at the east longitude (x of the image) and latitude (y of the image), both
 * in degrees, of each element centroid.
 */
class SWELongitudeLatitudeImageSubdomainGenerator : public MeshGenerator,
                                                    public MeshBaseImageSampler
{
public:
  static InputParameters validParams();

  SWELongitudeLatitudeImageSubdomainGenerator(const InputParameters & parameters);

  std::unique_ptr<MeshBase> generate() override;

protected:
  /// the mesh to modify
  std::unique_ptr<MeshBase> & _input;
};
