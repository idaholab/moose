# Generic independent fixed-porosity recovery fixture owned by solid_mechanics.
# Both test populations start on explicit porosity floors. The forced variant deliberately
# under-iterates the coupled (p,q,f0,f1) Newton so the generic fixed-porosity p-q recovery must
# finish each local solve without BISON gas physics. dtmin = dt makes any global timestep cut fail.

!include prescribed_two_population_active_floor.i

[Postprocessors]
  [accepted_dt]
    type = TimestepSize
    execute_on = TIMESTEP_END
  []
[]

[Executioner]
  end_time := 1.1
  dtmin = ${dt}
[]
