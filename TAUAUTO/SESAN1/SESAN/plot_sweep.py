
import sys
import matplotlib.pyplot as plt
import numpy as np

plt.switch_backend('Agg')

data_file = sys.argv[1]
index = int(sys.argv[2])

freq, gain, outpower = np.loadtxt(data_file, unpack=True)

fig, ax1 = plt.subplots(figsize=(8,4))

color_pwr = 'tab:blue'
color_gain = 'tab:red'

ax1.plot(freq, outpower, color=color_pwr, marker='o', label='Output Power')
ax1.set_xlabel("Frequency (GHz)")
ax1.set_ylabel("Output Power (W)", color=color_pwr)
ax1.tick_params(axis='y', labelcolor=color_pwr)
ax1.grid(True, alpha=0.3)

ax2 = ax1.twinx()
ax2.plot(freq, gain, color=color_gain, marker='s', label='Gain')
ax2.set_ylabel("Gain (dB)", color=color_gain)
ax2.tick_params(axis='y', labelcolor=color_gain)

lines1, labels1 = ax1.get_legend_handles_labels()
lines2, labels2 = ax2.get_legend_handles_labels()
ax1.legend(lines1 + lines2, labels1 + labels2, loc='best')

plt.title("Point {}".format(index))

plt.savefig("tiaobian_try/sweep_plot_{}.png".format(index), dpi=150, bbox_inches='tight')
plt.close()