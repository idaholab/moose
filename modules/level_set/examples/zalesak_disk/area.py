# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html

"""Plot the change in the area inside the front in Zalesak's slotted disk example."""

import matplotlib.pyplot as plt
import mooseutils

# Create Figure and Axes
figure = plt.figure(facecolor="white")
axes0 = figure.add_subplot(111)

# The percent change of the area from its initial value

data = mooseutils.PostprocessorReader("zalesak_disk_out.csv")
area = data["area"]
axes0.plot(
    data["time"],
    100 * (area - area[0]) / area[0],
    linewidth=1,
    color="blue",
    linestyle="-",
    label="Level set",
)

data = mooseutils.PostprocessorReader("zalesak_disk_reinit_out.csv")
area = data["area"]
axes0.plot(
    data["time"],
    100 * (area - area[0]) / area[0],
    linewidth=1,
    color="green",
    linestyle="-",
    label="Level set w/ SUPG and reinitialization",
)

data = mooseutils.PostprocessorReader("zalesak_disk_monolithic_out.csv")
area = data["area"]
axes0.plot(
    data["time"],
    100 * (area - area[0]) / area[0],
    linewidth=1,
    color="red",
    linestyle="-",
    label="Monolithic",
)

# x0-axis Settings
axes0.legend(loc="best")
axes0.set_xlabel("Time, t")

# y0-axis Settings
axes0.set_ylabel("Area change, %")

# Show figure and write png
plt.show()
figure.savefig("example_zalesak_disk_area.png")
