// LASERproject is a project to meet the needs for the "better eta laser"

#include <iostream>
#include <cmath>

#include "HelpingFunc.h"
#include "ExternalSource.h"
#include "ActiveMedium.h"
#include "SpectrumPlotter.h"
#include "LaserPipeline.h"

int main(int argc, char* argv[]) {
	if (argc > 1 && std::string(argv[1]) == "plot")
		return runPlotCommand(argc, argv);
	if (argc > 1 && std::string(argv[1]) == "laser")
		return runLaserPipeline();
	if (argc > 1 && std::string(argv[1]) == "design")
		return runLaserDesign(argc, argv);

	ExternalSource source(980);
	source.M_SetPower(1000);
	source.M_RunFor(10);

	ActiveMedium am("Yb:YAG");//any name listed in crossSections.txt
	am.M_SetIncomingRadiation(980);
	//am.M_IdentifyNearestEmission();
	am.M_SetMeanFreePath(1,1000);
	am.M_SetLength(1);
	am.M_ComputeEmissionsPerLength();
	am.M_ComputeEmissionsPerSec();
	am.M_SetRadius(0.002f);
	am.M_ComputeVolume();
	am.M_ComputeFlooding(1000);//pump power in W, the wavelength is the incoming radiation set above
	am.M_ComputeLaserProperties();
	am.M_PrintResults();
	
	//HELPING FUNCTIONS TEST
	//std::cout << 70_Z << std::endl;
	//std::cout << 1030_nm << std::endl;
	//std::cout << 70_Zr << std::endl;

	return EXIT_SUCCESS;
}