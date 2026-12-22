#pragma once

//asks for the pump, the active medium and the needed wavelength, then prints the resulting laser beam as a table
int runLaserPipeline();

//the other way round: from the needed wavelength [nm] to the media that give it and the light to pump them with
int runLaserDesign(int argc, char* argv[]);//handles: design [wavelength_nm]
