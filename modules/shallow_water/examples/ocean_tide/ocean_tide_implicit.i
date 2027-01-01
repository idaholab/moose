# Tides of the global ocean with implicit time integration. The time step is not limited by the
# gravity waves and is chosen to resolve the semidiurnal tide, independent of the cell size. See
# ocean_tide_base.i for the model.

!include ocean_tide_base.i

[Executioner]
  type = Transient
  solve_type = NEWTON
  [TimeIntegrator]
    type = BDF2
  []
  # four days
  end_time = 345600
  # About 1/75 of the period of the semidiurnal tide. On the mesh of refinement 5 the tidal range
  # is within 1% of the explicit result with this step and 7% too small with 1800 s.
  dt = 600
  nl_rel_tol = 1e-8
  # the residuals are volume and momentum rates integrated over cells of about 1e9 m^2 and larger
  nl_abs_tol = 1e-2
  nl_max_its = 15
  l_tol = 1e-4
  l_max_its = 100
  petsc_options_iname = '-pc_type -sub_pc_type -ksp_gmres_restart'
  petsc_options_value = 'asm ilu 100'
[]
