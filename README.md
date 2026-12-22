# LASERproject

A testing ground for laser parameter computations: a C++ console program that makes first estimates for a pump source and an active (gain) medium.

## How a laser works

"Laser" stands for *light amplification by stimulated emission of radiation*. It has three parts:

- a **pump**, which supplies energy, for example a lamp, a diode or another laser
- an **active medium**, whose atoms or ions absorb that energy and move to an excited state
- a **resonator**, usually two mirrors around the medium, one of them partly transparent

An excited atom can drop back on its own, emitting a photon in a random direction (spontaneous emission). It can also be triggered by a passing photon, and then emits a second one with the same wavelength, direction and phase (**stimulated emission**). When more atoms sit in the upper laser level than in the lower one (**population inversion**), stimulated emission outweighs absorption and light grows as it travels through the medium.

The mirrors send the light back and forth through the medium, amplifying it on each pass. Once the gain makes up for the losses, including the light let out through the partly transparent mirror, the laser reaches its **threshold**. The light that leaves through that mirror is the laser beam: nearly a single colour, coherent and highly directional.

The pump photons must carry at least as much energy as the laser photons, so in the lasers modelled here the pump wavelength is shorter than the output wavelength.

## What it can do

### Laser beam pipeline
```
LASERproject laser
```
Asks for the pump (spectrum, power, absorbed fraction), the active medium (material, emitter density, length, radius), and the resonator (output mirror reflectivity, other losses). It then lists the **wavelengths this setup can give**, each with its threshold and output power, and prints a table for the one you choose with the threshold, slope efficiency and continuous wave output power. Press Enter to accept the value in brackets.

The pump spectrum can be a single `line`, or continuous: a flat `band`, a `gaussian` (centre and full width at half maximum) or a `blackbody` (temperature, for lamps and the sun). The power given is the total optical power reaching the medium. With a continuous pump only the light inside the medium's absorption bands, listed in `absorptionBands.txt`, is absorbed, and only the part with a shorter wavelength than the output line.

When it asks for the active medium, it offers the five that absorb the pump best; pick one by number, or type any material name. They are ranked by the share of pump power inside their absorption bands, and equal shares (as with a single line inside several bands) by cross-section × lifetime, so the lowest threshold comes first. A single line pump outside a chosen medium's bands is still computed, with a note.

The list holds the lines of the material that are longer than the pump wavelength: the main line from `crossSections.txt` and the others from `laserLines.txt`. Tunable materials are listed in steps through their tuning range, with the cross-section reduced away from the peak by a Lorentzian line shape, and also accept any wavelength of the range typed in nm. Press Enter to take the line with the most output power. In a console, visible wavelengths (380 to 750 nm) are shown in green. Below the list, the same lines are plotted with their output power as height; a line that gives no beam shows as a single mark. The plot takes the window width at the moment it is printed.

The table also shows the population inversion and the emission inside the medium:

```
inversion needed   = (-ln R + other losses) / (2 × cross section × length)
pumped inversion   = excited density, pump rate × lifetime        (four levels)
                   = 2 × excited density - emitter density        (three levels, negative means none)
gain per pass      = exp(cross section × pumped inversion × length)
stimulated rate    = pumping rate - spontaneous rate              (above threshold, in photons/s)
spontaneous rate   = excited emitters / lifetime
```

Above threshold the inversion stays at the needed value, and the extra pumping goes into stimulated emission.

```
threshold  = pump power at which round trip gain equals the losses
slope      = absorbed fraction × (pump wavelength / output wavelength) × (-ln R) / (-ln R + other losses)
output     = slope × (pump power - threshold)
```

This is an ideal estimate: the pump and laser beam fill the same cylinder, every absorbed pump photon excites one emitter, and there is no heating or gain saturation by other lines. It assumes optical pumping, so it does not describe electrically pumped lasers such as He-Ne, Ar+, CO2, KrF or GaAs diodes.

### Design from a wavelength
```
LASERproject design [wavelength_nm]
```
Gives the wavelength you need and returns the media that can produce it, with the absorption bands the pump light must contain and a suggested pump wavelength (the middle of the band closest to the laser line, which wastes the least energy). Media are ordered by their threshold pump power for the same rod and resonator: 0.1 m long, 2 mm radius, 10 per thousand, 0.95 output mirror, 0.02 other losses and 0.9 absorbed. Tunable media match anywhere in their range, others within half a linewidth of a line (at least 1 nm). If nothing matches, the nearest line is named.

### Pump source (`ExternalSource`)
- Set a source by wavelength in nm (values above 118), or by atomic number (118 and below).
  - By wavelength: reports the element and ion with the closest spectral line.
  - By atomic number: loads that element's spectral lines from 199.9 nm upwards.
- Set the output power in W and run it for a time in ns, to get the number of photons emitted and that number divided by 4π.
- With several lines, the energy is split equally between them.
- Or give it a continuous spectrum: `ExternalSource(PumpShape::Band, 400, 900)`, `ExternalSource(PumpShape::Gaussian, 808, 30)` or `ExternalSource(PumpShape::Blackbody, 6000)`.

### Active medium (`ActiveMedium`)
- Pick a medium by name from `crossSections.txt`, or by emitter and host atomic numbers.
- Set the emitter density (per thousand) and the length (m), to get:
  - mean free path and mean free time of a photon
  - emissions per travel through the medium and per second
  - output photons per second, with a 99 % reflective output mirror
- Set the radius (m) as well to get the volume of a cylindrical medium, and then its **flooding**, meaning the excitation of every emitter in that volume:
  - number of emitters, the pump energy needed to excite them and the energy they can give back as laser photons
  - minimum pump power to make up for spontaneous decay, `P_min = N·h·c / (pump wavelength × lifetime)`
  - for a given power `P`, the time to flood, `-lifetime × ln(1 - P_min / P)`, or the highest excited fraction if `P` is not enough
- `M_ComputeLaserProperties` uses the upper state lifetime `τ` and the linewidth `Δν`:
  - saturation intensity, `h·ν / (σ·τ)`
  - threshold pump power, from the inversion `-ln(R) / (2·σ·L)` needed to overcome the output mirror. Three-level media (ruby, Er:glass) must first excite half of the emitters. Needs the volume and pump wavelength
  - linewidth in nm, shortest (Gaussian transform-limited) pulse `0.441 / Δν`, and coherence length `c / Δν`
  - longitudinal mode spacing `c / (2·n·L)` and the number of modes within the linewidth, taking the cavity to be as long as the medium
- `M_IdentifyNearestEmission` finds the emitter's first spectral line above a given pump wavelength. These are lines of free atoms and ions, not of the doped material, and the call replaces the wavelength taken from the table.

### Lookup helpers (`HelpingFunc.h`)
| Call | Returns |
|---|---|
| `70_Z` | element name (`Ytterbium`) |
| `70_Zr` | atomic radius in ångström (`2.4`) |
| `1030_nm` | symbol of the element with the closest spectral line |

### Spectrum plot
Draws an element's spectral lines in the terminal (wavelength across, relative intensity up, on a log scale):

```
LASERproject plot <symbol> [ion] [min_nm max_nm]
```

For example `plot Yb`, `plot Yb 2` (singly ionised Yb; 1 is neutral) or `plot Ne 600 700`.

The plot fits the window and redraws when you resize it; press `q` or Esc to quit. When the output is redirected it prints once, 100 × 30 characters. Where several lines share a column, the strongest is shown, and lines with no listed intensity are drawn at the minimum height. Intensities from different ions or sources are not on a common scale, so compare heights with care.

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
am.M_SetIncomingRadiation(980);    // pump wavelength, nm
am.M_SetRadius(0.002f);            // m
am.M_ComputeVolume();
am.M_ComputeFlooding(1000);        // pump power, W
am.M_ComputeLaserProperties();
am.M_PrintResults();
```

## Build and run

1. Open `LASERproject.sln` in Visual Studio. The project uses C++17 and the v145 platform toolset; with an older Visual Studio, retarget the project first.
2. Press **Ctrl+F5**.

The inputs are set in `main`, in `LASERproject.cpp`. The program reads its `.txt` data files from the working directory, so if you start the `.exe` yourself, run it from the project folder.

## License

See [LICENSE](LICENSE).
