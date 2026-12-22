#include "ExternalSource.h"

ExternalSource::ExternalSource(unsigned int lambda) {
	if (lambda > 118) {
		this->m_Wavelengths.push_back(lambda);
		this->M_IdentifyElement();
	}
	else {
		this->m_Z = lambda;
		std::ifstream in("periodic_table.txt", std::ios::in);
		std::string line;
		unsigned int Z;
		std::string Element;
		std::string Symbol;
		while (!in.eof()) {
			std::getline(in, line);
			Z = atoi(line.substr(0, line.find(",")).c_str());
			Element = line.substr(line.find(",") + 1, line.find(",", line.find(",") + 1) - line.find(",") - 1);
			Symbol = line.substr(line.find(",", line.find(",") + 1) + 1, line.find(",", line.find(",", line.find(",") + 1) + 1) - line.find(",", line.find(",") + 1) - 1);
			if (this->m_Z == Z)
				break;
		}
		in.close();
		this->m_Symbol = Symbol;
		this->M_IdentifyEmissions();
	}

	std::cout << "DON'T FORGET TO ALSO SET THE OUTPUT POWER OF THE SOURCE" << std::endl;
}

void ExternalSource::M_SetPower(float power) {
	this->m_OutputPower = power;
	if (this->M_IsContinuous()) {
		std::cout << "===================PUMP ESTABLISHED====================" << std::endl;
		std::cout << "THIS PUMP EMITS A " << this->M_Description() << std::endl;
		std::cout << "POWER OUTPUT: " << power << " W" << std::endl;
		std::cout << "=======================================================" << std::endl;
		return;
	}
	auto iterDecays = this->m_Wavelengths.begin();

	std::cout << "===================PUMP ESTABLISHED====================" << std::endl;
	std::cout << "THIS PUMP EMITS IN: " << *iterDecays << " nm (" << c / *iterDecays / 1E-9 << " Hz)";
	++iterDecays;
	while (iterDecays != this->m_Wavelengths.end()) {
		std::cout << ", " << *iterDecays << " nm (" << c / *iterDecays / 1E-9 << " Hz)";
		++iterDecays;
	}
	std::cout << "." << std::endl;
	std::cout << "POWER OUTPUT: " << power << " W" << std::endl;
	std::cout << "=======================================================" << std::endl;
}

void ExternalSource::M_RunFor(unsigned long time) {//time in nanoseconds
	auto iterDecays = this->m_Wavelengths.begin();
	float totalEnergy = this->m_OutputPower * time * 1E-9;
	//the energy is assumed to be split equally between the spectral lines
	float energyPerLine = totalEnergy / this->m_Wavelengths.size();
	float photons = 0;
	if (this->M_IsContinuous()) {
		double fraction = 0, meanWavelength = 0;
		this->M_Portion(0, 1E9, fraction, meanWavelength);
		photons = totalEnergy / (h * c / (meanWavelength * 1E-9));
		iterDecays = this->m_Wavelengths.end();//there are no separate lines
	}
	while (iterDecays != this->m_Wavelengths.end()) {
		photons += energyPerLine / (h * c / (*iterDecays * 1E-9));
		++iterDecays;
	}
	std::cout << "=====================RUNNING PUMP======================" << std::endl;
	std::cout << "AFTER RUNNING FOR " << time << " ns," << std::endl;
	std::cout << "IT GENERATED " << photons << " photons." << std::endl;
	std::cout << "FLUX [photons/sr]: " << photons / 4 / pi << std::endl;
	std::cout << "=======================================================" << std::endl;
}

void ExternalSource::M_IdentifyEmissions() {
	std::string element = this->m_Symbol;
	std::ifstream in("spectraVisibleEmissions.txt", std::ios::in);
	std::string line;
	float wavelength = 0;
	while (!in.eof()) {
		std::getline(in, line);
		if (element.compare(line.substr(0, line.find("\t"))) == 0) {
			wavelength = atof(line.substr(line.find("\"") + 1, line.find("\"", line.find("\"") + 1) - line.find("\"")).c_str());
			if (wavelength > 199)
				this->m_Wavelengths.push_back(wavelength);
		}
	}
	std::cout << "========================SOURCE=======================" << std::endl;
	std::cout << "YOU HAVE SET A SOURCE OF " << this->m_Symbol << std::endl;
	std::cout << "IT HAS " << this->m_Wavelengths.size() << " SPECTRAL LINES" << std::endl;
	std::cout << "=====================================================" << std::endl;
}

void ExternalSource::M_IdentifyElement() {
	std::ifstream in("spectraVisibleEmissions.txt", std::ios::in);
	std::string line;
	float diff = 1000;
	float wavelength = 0;
	std::string element;
	int ion = 0;
	while (!in.eof()) {
		std::getline(in, line);
		wavelength = atof(line.substr(line.find("\"") + 1, line.find("\"", line.find("\"") + 1) - line.find("\"")).c_str());
		if (fabs(wavelength - this->m_Wavelengths.at(0)) < diff) {
			diff = fabs(wavelength - this->m_Wavelengths.at(0));
			element = line.substr(0, line.find("\t"));
			ion = atoi(line.substr(line.find("\t") + 1, line.find("\"") - line.find("\t") - 1).c_str());
		}
	}
	this->m_Symbol = element;
	in = std::ifstream("periodic_table.txt", std::ios::in);
	unsigned int Z;
	std::string Element;
	std::string Symbol;
	while (!in.eof()) {
		std::getline(in, line);
		Z = atoi(line.substr(0, line.find(",")).c_str());
		Element = line.substr(line.find(",") + 1, line.find(",", line.find(",") + 1) - line.find(",") - 1);
		Symbol = line.substr(line.find(",", line.find(",") + 1) + 1, line.find(",", line.find(",", line.find(",") + 1) + 1) - line.find(",", line.find(",") + 1) - 1);
		if (Symbol.compare(element) == 0)
			break;
	}
	in.close();
	this->m_Z = Z;
	std::cout << "========================SOURCE=======================" << std::endl;
	std::cout << "YOU HAVE SET A SOURCE EMITTING AT: " << this->m_Wavelengths.at(0) << " nm" << std::endl;
	std::cout << "CLOSEST ION EMITTING THIS WAVE IS: " << element << ion << std::endl;
	std::cout << "=====================================================" << std::endl;
}

ExternalSource::ExternalSource(PumpShape shape, double first, double second)
	: m_Shape(shape), m_First(first), m_Second(second) {
	bool valid = first > 0 && (shape != PumpShape::Band || second > first) && (shape != PumpShape::Gaussian || second > 0);
	if (shape == PumpShape::Lines || !valid)
		throw std::invalid_argument("not a valid continuous spectrum");
}

std::string ExternalSource::M_Description() const {
	std::ostringstream text;
	if (this->m_Shape == PumpShape::Band)
		text << "flat band, " << this->m_First << " to " << this->m_Second << " nm";
	else if (this->m_Shape == PumpShape::Gaussian)
		text << "gaussian, " << this->m_First << " nm, width " << this->m_Second << " nm";
	else if (this->m_Shape == PumpShape::Blackbody)
		text << "blackbody, " << this->m_First << " K";
	return text.str();
}

double ExternalSource::M_Density(double wavelength) const {
	const double planck = 6.62607015E-34, light = 299792458., boltzmann = 1.380649E-23, stefan = 5.670374E-8, pi = 3.14159265358979;
	if (this->m_Shape == PumpShape::Band)
		return 1 / (this->m_Second - this->m_First);
	if (this->m_Shape == PumpShape::Gaussian) {
		double sigma = this->m_Second / 2.354820045;//from the full width at half maximum
		return std::exp(-std::pow((wavelength - this->m_First) / sigma, 2) / 2) / (sigma * std::sqrt(2 * pi));
	}
	double l = wavelength * 1E-9;
	double radiance = 2 * pi * planck * light * light / std::pow(l, 5) / std::expm1(planck * light / (l * boltzmann * this->m_First));
	return radiance / (stefan * std::pow(this->m_First, 4)) * 1E-9;
}

void ExternalSource::M_Portion(double from, double to, double& fraction, double& meanWavelength) const {
	fraction = meanWavelength = 0;
	//the wavelengths that carry practically all of the power
	double low = 0, high = 0;
	if (this->m_Shape == PumpShape::Band) {
		low = this->m_First;
		high = this->m_Second;
	}
	else if (this->m_Shape == PumpShape::Gaussian) {
		low = this->m_First - 3 * this->m_Second;
		high = this->m_First + 3 * this->m_Second;
	}
	else if (this->m_Shape == PumpShape::Blackbody) {
		double peak = 2.897771955E6 / this->m_First;//Wien, [nm]
		low = 0.1 * peak;
		high = 100 * peak;
	}
	low = std::max({ low, from, 1. });
	high = std::min(high, to);
	if (high <= low)
		return;

	//midpoint integration with logarithmic steps
	const int steps = 4000;
	const double ratio = std::pow(high / low, 1. / steps);
	double moment = 0, start = low;
	for (int i = 0; i < steps; ++i, start *= ratio) {
		double middle = start * (1 + ratio) / 2;
		double share = this->M_Density(middle) * start * (ratio - 1);
		fraction += share;
		moment += share * middle;
	}
	if (fraction > 0)
		meanWavelength = moment / fraction;
}

