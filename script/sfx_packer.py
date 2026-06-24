import sys
import os
import struct
import wave

def convert_wav_to_c(input_file, output_prefix):
    if not os.path.exists(input_file):
        print(f"Error: {input_file} not found")
        return

    with wave.open(input_file, 'rb') as w:
        params = w.getparams()
        nchannels, sampwidth, framerate, nframes = params[:4]
        
        if sampwidth != 2:
            print(f"Error: {input_file} must be 16-bit PCM")
            return
            
        # Read frames and convert to list of int16
        frames = w.readframes(nframes)
        samples = struct.unpack(f"<{nframes * nchannels}h", frames)
        
        # If stereo, mix to mono
        if nchannels == 2:
            samples = [(samples[i] + samples[i+1]) // 2 for i in range(0, len(samples), 2)]
            
        # Resample if not 22050 (very basic)
        # For now, we assume 22050Hz for simplicity or just play at wrong speed
        
    name = os.path.basename(input_file).split('.')[0]
    c_name = f"{output_prefix}_{name}.c"
    h_name = f"{output_prefix}_{name}.h"
    
    with open(c_name, 'w') as f:
        f.write(f'#include "engine/audio/audio.h"\n\n')
        f.write(f'const int16_t asset_{name}_data[] = {{\n    ')
        for i, s in enumerate(samples):
            f.write(f"{s}, ")
            if (i + 1) % 12 == 0:
                f.write("\n    ")
        f.write(f"\n}};\n\n")
        f.write(f'const blit_audio_sample_t asset_{name} = {{\n')
        f.write(f'    .data = asset_{name}_data,\n')
        f.write(f'    .length = {len(samples)}\n')
        f.write(f'}};\n')
        
    with open(h_name, 'w') as f:
        f.write(f'#ifndef ASSET_{name.upper()}_H\n')
        f.write(f'#define ASSET_{name.upper()}_H\n\n')
        f.write(f'#include "engine/audio/audio.h"\n\n')
        f.write(f'extern const blit_audio_sample_t asset_{name};\n\n')
        f.write(f'#endif\n')

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Usage: sfx_packer.py <input.wav> <output_prefix>")
    else:
        convert_wav_to_c(sys.argv[1], sys.argv[2])
