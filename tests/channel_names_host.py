"""Exercise production long-name storage on simulated NOR, including write failures."""
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
subprocess.run(['gcc','-std=c11', '-DCHANNEL_NAMES16=1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-DCHANNELS_HOST_TEST','-DSETTINGS_ENABLE_SAVE=1','-Isrc','tests/channel_names_host.c','src/store/channels.c','src/radio/tones.c','-o','build/channel_names_host'],cwd=root,check=True)
subprocess.run(['build/channel_names_host'],cwd=root,check=True)

subprocess.run(['gcc','-std=c11','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-DSETTINGS_ENABLE_SAVE=1','-Isrc','tests/channel_names_off_host.c','src/store/channels.c','src/radio/tones.c','-o','build/channel_names_off_host'],cwd=root,check=True)
subprocess.run(['build/channel_names_off_host'],cwd=root,check=True)

# UI_LANGUAGE=9: UTF-8 names (src/store/channels.c), including the 16-byte cap of CHANNEL_NAMES16=1
subprocess.run(['gcc','-std=c11','-DUI_LANGUAGE=9','-DCHANNEL_NAMES16=1','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-DCHANNELS_HOST_TEST','-DSETTINGS_ENABLE_SAVE=1','-Isrc','tests/channel_names_host.c','src/store/channels.c','src/radio/tones.c','-o','build/channel_names_zh_host'],cwd=root,check=True)
subprocess.run(['build/channel_names_zh_host'],cwd=root,check=True)
