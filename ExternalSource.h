#pragma once

#include <iostream>
#include <vector>
#include <map>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <string>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cmath>

//shape of the emitted spectrum
enum class PumpShape {
	Lines,//one wavelength or the lines of an element
	Band,//flat between two wavelengths [nm]
	Gaussian,//centre and full width at half maximum [nm]
	Blackbody//temperature [K], lamp or sun like
};

class ExternalSource {
private:
	std::vector<unsigned int> m_Wavelengths;
	float m_Area;
	float h = 6.62607004E-34;//m2 kg/s
	float c = 299792458;//m/s
	float pi = 3.1415926535;
	float m_OutputPower;//W
	unsigned int m_Z;//atomic number
	std::string m_Symbol;
	PumpShape m_Shape = PumpShape::Lines;
	double m_First = 0;//band start, gaussian centre or temperature
	double m_Second = 0;//band end or gaussian width

	double M_Density(double wavelength) const;//share of the power per nm

public:
	ExternalSource(unsigned int lambda);
	ExternalSource(PumpShape shape, double first, double second = 0);//continuous spectrum
	bool M_IsContinuous() const { return this->m_Shape != PumpShape::Lines; }
	std::string M_Description() const;//the continuous spectrum in words
	//part of the power of a continuous spectrum between two wavelengths [nm], and the mean wavelength of that part
	void M_Portion(double from, double to, double& fraction, double& meanWavelength) const;
	virtual ~ExternalSource() {};
	void M_IdentifyEmissions();
	void M_IdentifyElement();
	void M_SetPower(float power);

	void M_RunFor(unsigned long time);//time in seconds to run the light

};

