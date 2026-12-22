# LASERproject

A testing ground for laser parameter computations: a C++ console program that makes first estimates for a pump source and an active (gain) medium.

## What it can do

### Pump source (`ExternalSource`)
- Set a source by wavelength in nm (values above 118), or by atomic number (118 and below).
  - By wavelength: reports the element and ion with the closest spectral line.
  - By atomic number: loads that element's spectral lines from 199.9 nm upwards.
- Set the output power in W and run it for a time in ns, to get the number of photons emitted and that number divided by 4π.
- With several lines, the energy is split equally between them.

### Active medium (`ActiveMedium`)
- Pick a medium by name from `crossSections.txt`, or by emitter and host atomic numbers.
- Set the emitter density (per thousand) and the length (m), to get:
  - mean free path and mean free time of a photon
  - emissions per travel through the medium and per second
  - output photons per second, with a 99 % reflective output mirror
- `M_IdentifyNearestEmission` finds the emitter's first spectral line above a given pump wavelength. These are lines of free atoms and ions, not of the doped material, and the call replaces the wavelength taken from the table.

### Lookup helpers (`HelpingFunc.h`)
| Call | Returns |
|---|---|
| `70_Z` | element name (`Ytterbium`) |
| `70_Zr` | atomic radius in ångström (`2.4`) |
| `1030_nm` | symbol of the element with the closest spectral line |

## Available media

| Type | Names |
|---|---|
| Crystals | `Nd:YAG`, `Yb:YAG`, `Er:YAG`, `Ho:YAG`, `Tm:YAG`, `Nd:YLF`, `Nd:YVO4`, `Nd:LSB`, `Cr:Al2O3 (ruby)`, `Ti:sapphire`, `Alexandrite`, `Cr:LiSAF`, `Cr:LiCAF`, `Cr:LiSGAF` |
| Glass | `Nd:glass`, `Er:glass` |
| Gas | `He-Ne`, `Ar+`, `CO2`, `KrF` |
| Other | `Rhodamine 6G`, `GaAs (semiconductor)` |

To add a medium, add a row to `crossSections.txt`. The columns are described at the top of that file.

## Example

```cpp
ExternalSource source(980);        // pump at 980 nm
source.M_SetPower(1000);           // W
source.M_RunFor(10);               // ns

ActiveMedium am("Yb:YAG");
am.M_SetMeanFreePath(1);           // emitter density, per thousand
am.M_SetLength(1);                 // m
am.M_ComputeEmissionsPerLength();
am.M_ComputeEmissionsPerSec();
am.M_PrintResults();
```

## Build and run

1. Open `LASERproject.sln` in Visual Studio. The project uses C++17 and the v145 platform toolset; with an older Visual Studio, retarget the project first.
2. Press **Ctrl+F5**.

The inputs are set in `main`, in `LASERproject.cpp`. The program reads its `.txt` data files from the working directory, so if you start the `.exe` yourself, run it from the project folder.

## Limitations

- **Simple model.** The mean free path is `1 / (emitter density × cross-section)` and assumes every emitter is excited. This is a best case, and unrealistic for the gas, dye and semiconductor entries.
- **Unused data.** The upper state lifetime and linewidth are reported or stored but do not enter any calculation. The pump and the active medium are computed independently.
- **Unlisted pairs.** A pair that is not in the table falls back to an estimate based on the host's atomic size, which does not depend on the emitter.
- **Unchecked values.** Rows marked `unconfirmed` in `crossSections.txt`, and all reference densities, have not been checked against a source. Verify any value before relying on it.
- **Not implemented.** Volume and flooding computations are not finished.

## License

See [LICENSE](LICENSE).
