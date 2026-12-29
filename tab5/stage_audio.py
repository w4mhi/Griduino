# Collect the spoken letters and digits for "pio run -t uploadfs".
# examples/DAC_grid_names/male/a_bwh_16.wav  -->  .pio/data/audio/a.wav
import os
import shutil

Import("env")  # noqa: F821  (provided by PlatformIO)

project = env.subst("$PROJECT_DIR")  # noqa: F821
source = os.path.join(project, "..", "examples", "DAC_grid_names", "male")
target = os.path.join(project, ".pio", "data", "audio")
os.makedirs(target, exist_ok=True)
for name in os.listdir(source):
    if name.endswith("_bwh_16.wav"):
        shutil.copyfile(os.path.join(source, name), os.path.join(target, name[0] + ".wav"))
