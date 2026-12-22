#pragma once

#include <iostream>
#include <vector>
#include <fstream>
#include <string>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cmath>
#include <execution>

struct LaserOutput {//continuous wave laser beam
	bool reachable = false;//false if there are too few emitters for the losses
	double thresholdPower = 0;//incident pump power needed to start lasing [W]
	double slopeEfficiency = 0;//output per incident pump watt above threshold
	double power = 0;//[W]
	double photonsPerSecond = 0;
	double intensity = 0;//power over the cross area of the medium [W/m^2]
	double crossSection = 0;//at the output wavelength [cm^2]
	double lifetime = 0;//[s]
	int levels = 4;
	//population inversion, upper minus lower laser level [1/m^3]
	double thresholdInversion = 0;//needed to make up for the losses
	double pumpedInversion = 0;//what the pump would build up without lasing, negative if none
	double gainCoefficient = 0;//small signal gain at that inversion [1/m]
	double singlePassGain = 1;//light out over light in for one pass
	//emission inside the medium while running [photons/s]
	double stimulatedRate = 0;
	double spontaneousRate = 0;
};

struct OutputLine {//one wavelength a medium can lase at
	double wavelength = 0;//[nm]
	double crossSection = 0;//[m^2]
};

class ActiveMedium {
private:
	unsigned int m_Zemission;
	unsigned int m_Ztransparence;
	float m_Emission;
	float m_Length = 0;
	float m_Radius = 0;//or beam [m]
	std::string m_FormFactor = "cylinder";//to compute volume
	float m_Reflection;//the semi-reflexive mirror (~99%)
	float m_PrimaryPopInversionRadiation = 0;//pump wavelength [nm]
	float m_MeanFreePath;
	float m_MeanFreeTime;
	float m_EmissionsPerTravel;
	float m_EmissionsPerSecond;
	float m_OpticalDensity;//refractive index
	float m_OutputPhotonsPerSecond;//number of photons getting out of the AM to form the output laser
	float m_NumberEmissionAtoms;//for flooding purposes
	float m_Volume = 0;//[m^3]
	float m_EmitterDensity = 0;//[1/m^3], only known for the materials in the table
	//flooding results, valid when m_FloodPumpPower > 0
	float m_FloodPumpPower = 0;//[W]
	float m_FloodEnergy = 0;//pump energy that excites every emitter once [J]
	float m_StoredEnergy = 0;//energy the excited emitters can give back as laser photons [J]
	float m_FloodMinPower = 0;//power needed to make up for spontaneous decay [W]
	float m_FloodTime = 0;//time to excite every emitter, 0 if never reached [s]
	float m_ExcitedFraction = 0;//highest excited fraction the pump can reach
	std::string m_Material;//name from crossSections.txt, empty if the emitter/host pair is not listed
	float m_CrossSection = 0;//stimulated emission cross section [m^2]
	float m_Lifetime = 0;//upper state lifetime [s]
	float m_SiteDensity = 0;//density that "per thousand" refers to: host sites, gas or solvent particles [1/m^3]
	float m_Linewidth = 0;//[THz], 0 if not listed
	std::string m_Source;//where the values come from
	int m_Levels = 4;//3 or 4 level system
	float m_TuneMin = 0;//tuning range [nm], 0 if the material is not tunable
	float m_TuneMax = 0;
	//lifetime and linewidth results, valid when m_SaturationIntensity > 0
	float m_SaturationIntensity = 0;//[W/m^2]
	float m_LinewidthWavelength = 0;//[nm], 0 if the linewidth is not listed
	float m_ModeSpacing = 0;//longitudinal mode spacing [Hz]
	float m_Modes = 0;//longitudinal modes within the linewidth
	float m_ShortestPulse = 0;//[s]
	float m_CoherenceLength = 0;//[m]
	float m_ThresholdPower = 0;//absorbed pump power needed to start lasing, 0 if not computed [W]
	bool m_ThresholdUnreachable = false;//too few emitters to overcome the mirror losses

	void M_setVolume();
	bool M_LoadCrossSection();//looks up crossSections.txt by material name, or by emitter/host pair if no name was given

public:
	ActiveMedium(unsigned int Z1, float n = 1, unsigned int Z2 = 0);//constructor for the AM, taking the emission atom Z1, the transparent atom Z2 and the optical density of the transparent medium
	ActiveMedium(const std::string& material);//takes all the data for a material listed in crossSections.txt
	virtual ~ActiveMedium() {};
	void M_SetIncomingRadiation(float wavelength);
	void M_IdentifyNearestEmission();//closest after (lower freq.) the pop. inversion of Z1
	void M_SetMeanFreePath(float density, float molecularDistance = 0);//this sets the mean free path and free time of the photons in the active medium, density should be in "per thousand"; the molecular distance parameter adds the crystaline netword constant, basically it adds some free space where nothing is found by the photon - in pm
	void M_ComputeEmissionsPerLength();//considering MFP, this method computes the number of induced emissions for a single initial photon if it travels the entire length of the medium
	void M_ComputeEmissionsPerSec();//considering MFT, this method computes the number of induced emissions per second for a single photon travelling through the medium
	void M_SetLength(float l);//sets the length[m] of the AM in the dimension parallel to the preferred direction of travel
	void M_SetForm(std::string form = "cylinder");//only the cylinder is implemented
	void M_SetRadius(float r);//sets the radius[m] of the AM (or of the pumped beam)
	void M_ComputeVolume();//needs the length and the radius
	void M_ComputeFlooding(float pumpPower);//pump power in W; needs the volume, the incoming radiation and M_SetMeanFreePath. Assumes all pump light is absorbed
	void M_ComputeLaserProperties();//uses the lifetime and linewidth; call after M_SetMeanFreePath, the length, and for the threshold the volume and incoming radiation
	static std::vector<std::string> M_ListMaterials();//the names in crossSections.txt
	float M_GetEmissionWavelength() const { return this->m_Emission; }
	//wavelength ranges [nm] the material absorbs, from absorptionBands.txt, empty if none are listed
	std::vector<std::pair<double, double>> M_AbsorptionBands() const;
	//cross section times upper state lifetime, the larger it is the lower the lasing threshold
	double M_GetMeritFigure() const { return static_cast<double>(this->m_CrossSection) * this->m_Lifetime; }
	double M_GetLinewidth() const { return this->m_Linewidth; }//[THz], 0 if not listed
	bool M_IsTunable() const { return this->m_TuneMax > 0; }
	//the discrete spectrum available with this pump wavelength [nm]: the listed lines, plus steps through the tuning range
	std::vector<OutputLine> M_OutputLines(double pumpWavelength) const;
	//the line at any wavelength of the tuning range, false if outside it
	bool M_TunedLine(double wavelength, OutputLine& line) const;
	//makes a line the output wavelength; call after M_SetMeanFreePath and after the lines were listed
	void M_SelectLine(const OutputLine& line);
	//needs the length, the radius, the incoming radiation and M_SetMeanFreePath
	LaserOutput M_ComputeOutput(double pumpPower, double absorbedFraction, double reflection, double internalLoss) const;
	void M_PrintResults() const;//prints the computed parameters, call after the compute methods
};

