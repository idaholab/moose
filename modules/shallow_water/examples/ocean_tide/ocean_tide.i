# Tides of the global ocean with explicit time integration. The time step follows from the CFL
# condition of the gravity waves in the deepest cells and is proportional to the cell size, about
# 65 s for the default mesh. See ocean_tide_base.i for the model.

!include ocean_tide_base.i

[Postprocessors]
  [dt]
    type = SWECFLTimeStepSize
  []
[]

[Executioner]
  type = Transient
  [TimeIntegrator]
    type = ExplicitSSPRungeKutta
    order = 2
  []
  # four days
  end_time = 345600
  [TimeStepper]
    type = PostprocessorDT
    postprocessor = dt
  []
[]
