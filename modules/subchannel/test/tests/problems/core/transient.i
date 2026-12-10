# Added to assembly.i or core_mixed.i: a few time steps after the pin linear heat rate rises from
# zero, so the crossflow of the previous time step enters the lateral momentum equation of every
# assembly
[ICs]
  [q_prime_ic]
    value = 0
  []
[]

[AuxKernels]
  [q_prime_step]
    type = ConstantAux
    variable = q_prime
    value = ${q_prime}
    execute_on = 'timestep_begin'
  []
[]

[Executioner]
  type = Transient
  num_steps = 3
  dt = 0.05
[]
