#include "ActiveMedium.h"

ActiveMedium::ActiveMedium(unsigned int Z1, float n, unsigned int Z2) {
	this->m_Reflection = 0.99;
	this->m_Zemission = Z1;
	this->m_Ztransparence = Z2;
	this->m_OpticalDensity = n;
}

ActiveMedium::ActiveMedium(const std::string& material) {
	this->m_Reflection = 0.99;
	this->m_Material = material;
	if (!this->M_LoadCrossSection())
		throw std::invalid_argument("material not listed in crossSections.txt: " + material);
}

void ActiveMedium::M_IdentifyNearestEmission() {
	//get all emissions of Z1
	std::vector<float> emissionsOfZ;
	std::ifstream in("periodic_table.txt", std::ios::in);
	unsigned int Z;
	std::string Element;
	std::string Symbol;
	std::string line;
	while (!in.eof()) {
		std::getline(in, line);
		Z = atoi(line.substr(0, line.find(",")).c_str());
		Element = line.substr(line.find(",") + 1, line.find(",", line.find(",") + 1) - line.find(",") - 1);
		Symbol = line.substr(line.find(",", line.find(",") + 1) + 1, line.find(",", line.find(",", line.find(",") + 1) + 1) - line.find(",", line.find(",") + 1) - 1);
		if (Z == this->m_Zemission)
			break;
	}
	in.close();

	in = std::ifstream("spectraVisibleEmissions.txt", std::ios::in);
	float wavelength = 0;
	while (!in.eof()) {
		std::getline(in, line);
		if (Symbol.compare(line.substr(0, line.find("\t"))) == 0) {
			wavelength = atof(line.substr(line.find("\"") + 1, line.find("\"", line.find("\"") + 1) - line.find("\"")).c_str());
			if (wavelength > 199)
				emissionsOfZ.push_back(wavelength);
		}
	}
	std::sort(std::execution::par_unseq, emissionsOfZ.begin(), emissionsOfZ.end());

	for (auto wl : emissionsOfZ) {
		if (wl > this->m_PrimaryPopInversionRadiation) {
			this->m_Emission = wl;
			break;
		}
	}

	std::cout << "=====================ACTIVE MEDIUM=====================" << std::endl;
	std::cout << "THE ACTIVE MEDIUM EMITS AT " << this->m_Emission << " nm" << std::endl;
	std::cout << "=====================================================" << std::endl;
}

void ActiveMedium::M_SetIncomingRadiation(float wavelength) {
	this->m_PrimaryPopInversionRadiation = wavelength;
}

bool ActiveMedium::M_LoadCrossSection() {
	std::ifstream in("crossSections.txt", std::ios::in);
	if (!in) {
		std::cout << "WARNING: crossSections.txt NOT FOUND" << std::endl;
		return false;
	}
	std::string line;
	while (std::getline(in, line)) {
		if (line.empty() || line[0] == '#')
			continue;
		std::stringstream row(line);
		std::string name, zEmitter, zHost, index, wavelength, crossSection, lifetime, linewidth, density, source;
		std::getline(row, name, ',');
		std::getline(row, zEmitter, ',');
		std::getline(row, zHost, ',');
		std::getline(row, index, ',');
		std::getline(row, wavelength, ',');
		std::getline(row, crossSection, ',');
		std::getline(row, lifetime, ',');
		std::getline(row, linewidth, ',');
		std::getline(row, density, ',');
		std::getline(row, source, ',');
		if (!this->m_Material.empty()) {
			if (name != this->m_Material)
				continue;
			this->m_Zemission = atoi(zEmitter.c_str());
			this->m_Ztransparence = atoi(zHost.c_str());
			this->m_OpticalDensity = atof(index.c_str());//a pair lookup keeps the index given to the constructor
		}
		else if (atoi(zEmitter.c_str()) != this->m_Zemission || atoi(zHost.c_str()) != this->m_Ztransparence)
			continue;
		this->m_Material = name;
		this->m_Emission = atof(wavelength.c_str());
		this->m_CrossSection = atof(crossSection.c_str()) * 1E-4;//cm^2 to m^2
		this->m_Lifetime = atof(lifetime.c_str());
		this->m_Linewidth = atof(linewidth.c_str());
		this->m_SiteDensity = atof(density.c_str()) * 1E6;//1/cm^3 to 1/m^3
		this->m_Source = source;
		return true;
	}
	return false;
}

void ActiveMedium::M_SetMeanFreePath(float density, float molecularDistance) {
	if (this->M_LoadCrossSection()) {
		//mean free path = 1 / (emitter density * cross section), assuming every emitter is excited
		this->m_EmitterDensity = density / 1000. * this->m_SiteDensity;
		this->m_MeanFreePath = 1. / (this->m_EmitterDensity * this->m_CrossSection);//[m]
		this->m_MeanFreeTime = this->m_MeanFreePath * this->m_OpticalDensity / 299792458.;
		return;
	}
	std::cout << "NO CROSS SECTION FOR THIS PAIR, USING THE ATOM SIZE ESTIMATE (independent of the emitter)" << std::endl;

	std::ifstream in("periodic_table.txt", std::ios::in);
	std::vector<std::string> types = { "Gas","Metal","metal","Lanthanide","Actinide","Halogen" };
	std::string lineEmission;
	std::string lineTransparence;
	std::string line;
	unsigned int Z;
	float radiusEmission = 0;//the radius of the emitting atom
	float radiusTransparence = 0;//the radius of the refractive medium
	while (!in.eof()) {
		std::getline(in, line);
		Z = atoi(line.substr(0, line.find(",")).c_str());
		if (this->m_Zemission == Z)
			lineEmission = line;
		else if (this->m_Ztransparence == Z)
			lineTransparence = line;
		else if (lineTransparence.size() && lineEmission.size())
			break;
	}
	in.close();
	auto iterTypes = types.begin();
	while (iterTypes != types.end()) {
		size_t commaEmission = lineEmission.find(",", lineEmission.find(*iterTypes)) != std::string::npos ? lineEmission.find(",", lineEmission.find(*iterTypes)) + 1 : std::string::npos;
		size_t commaTransparence = lineTransparence.find(",", lineTransparence.find(*iterTypes)) != std::string::npos ? lineTransparence.find(",", lineTransparence.find(*iterTypes)) + 1 : std::string::npos;
		if (commaEmission != std::string::npos)
			radiusEmission = atof(lineEmission.substr(commaEmission, lineEmission.find(",", commaEmission) - commaEmission).c_str());
		if (commaTransparence != std::string::npos)
			radiusTransparence = atof(lineTransparence.substr(commaTransparence, lineTransparence.find(",", commaTransparence) - commaTransparence).c_str());
		if (radiusEmission && radiusTransparence)
			break;
		iterTypes++;
	}

	//TOTAL DISTANCE OF A STRING OF ATOMS IN THE ACTIVE MEDIUM
	float transparenceAtomNo = 1000. / density - 1;
	//float emissionAtomNo = density;
	//the table radii are in angstrom (1 A = 100 pm), molecularDistance is already in pm
	float path = transparenceAtomNo * (radiusTransparence * 100 + molecularDistance) * 1E-12;//a photon travels freely through the transparent medium atoms and the space between the nodes of the crystaline net.
	this->m_MeanFreePath = path;//[m]
	this->m_MeanFreeTime = path * this->m_OpticalDensity / 299792458.;//light travels at c/n in the medium
}

void ActiveMedium::M_ComputeEmissionsPerLength() {
	this->m_EmissionsPerTravel = this->m_Length / this->m_MeanFreePath;
}

void ActiveMedium::M_ComputeEmissionsPerSec() {
	this->m_EmissionsPerSecond = 1 / this->m_MeanFreeTime;
	this->m_OutputPhotonsPerSecond = this->m_EmissionsPerSecond * (1 - this->m_Reflection);
}

void ActiveMedium::M_PrintResults() const {
	std::cout << "=====================ACTIVE MEDIUM=====================" << std::endl;
	if (!this->m_Material.empty()) {
		std::cout << "MATERIAL: " << this->m_Material << std::endl;
		std::cout << "EMISSION WAVELENGTH: " << this->m_Emission << " nm" << std::endl;
		std::cout << "UPPER STATE LIFETIME: " << this->m_Lifetime << " s" << std::endl;
		if (this->m_Linewidth > 0)
			std::cout << "LINEWIDTH: " << this->m_Linewidth << " THz" << std::endl;
		std::cout << "DATA SOURCE: " << this->m_Source << std::endl;
	}
	std::cout << "MEAN FREE PATH: " << this->m_MeanFreePath << " m" << std::endl;
	std::cout << "MEAN FREE TIME: " << this->m_MeanFreeTime << " s" << std::endl;
	std::cout << "EMISSIONS PER TRAVEL: " << this->m_EmissionsPerTravel << std::endl;
	std::cout << "EMISSIONS PER SECOND: " << this->m_EmissionsPerSecond << std::endl;
	std::cout << "OUTPUT PHOTONS PER SECOND: " << this->m_OutputPhotonsPerSecond << std::endl;
	if (this->m_Volume > 0)
		std::cout << "VOLUME: " << this->m_Volume << " m^3" << std::endl;
	if (this->m_FloodPumpPower > 0) {
		std::cout << "-----------------------FLOODING------------------------" << std::endl;
		std::cout << "EMITTERS IN THE VOLUME: " << this->m_NumberEmissionAtoms << std::endl;
		std::cout << "PUMP ENERGY TO EXCITE THEM ALL: " << this->m_FloodEnergy << " J" << std::endl;
		std::cout << "ENERGY STORED AS LASER PHOTONS: " << this->m_StoredEnergy << " J" << std::endl;
		std::cout << "MINIMUM PUMP POWER: " << this->m_FloodMinPower << " W" << std::endl;
		if (this->m_FloodTime > 0)
			std::cout << "FLOODED AT " << this->m_FloodPumpPower << " W AFTER " << this->m_FloodTime << " s" << std::endl;
		else
			std::cout << "NEVER FLOODED AT " << this->m_FloodPumpPower << " W, AT MOST " << this->m_ExcitedFraction * 100 << " % EXCITED" << std::endl;
	}
	std::cout << "=======================================================" << std::endl;
}

void ActiveMedium::M_SetLength(float l) {
	this->m_Length = l;
}

void ActiveMedium::M_SetForm(std::string form) {
	this->m_FormFactor = form;
}

void ActiveMedium::M_setVolume() {
	if (!this->m_FormFactor.empty() && (this->m_FormFactor[0] == 'C' || this->m_FormFactor[0] == 'c')) {
		this->m_Volume = this->m_Length * 3.14159 * std::powf(this->m_Radius, 2);
	}
	else {
		this->m_Volume = 0;
		std::cout << "ONLY THE CYLINDER FORM IS IMPLEMENTED" << std::endl;
	}
}

void ActiveMedium::M_SetRadius(float r) {
	this->m_Radius = r;
}

void ActiveMedium::M_ComputeVolume() {
	this->M_setVolume();
}

void ActiveMedium::M_ComputeFlooding(float pumpPower) {
	this->m_FloodPumpPower = 0;//no results unless everything needed is there
	if (this->m_Volume <= 0 || this->m_EmitterDensity <= 0 || this->m_PrimaryPopInversionRadiation <= 0 || pumpPower <= 0) {
		std::cout << "FLOODING NEEDS A LISTED MATERIAL, THE MEAN FREE PATH, THE VOLUME, THE PUMP WAVELENGTH AND A POSITIVE POWER" << std::endl;
		return;
	}
	if (this->m_PrimaryPopInversionRadiation >= this->m_Emission)
		std::cout << "WARNING: THE PUMP PHOTONS HAVE LESS ENERGY THAN THE EMITTED ONES" << std::endl;

	const double hc = 6.62607015E-34 * 299792458.;//[J m]
	double emitters = static_cast<double>(this->m_EmitterDensity) * this->m_Volume;
	double energy = emitters * hc / (this->m_PrimaryPopInversionRadiation * 1E-9);
	//with decay: excited(t) = pumpRate * lifetime * (1 - exp(-t / lifetime))
	double minPower = energy / this->m_Lifetime;

	this->m_FloodPumpPower = pumpPower;
	this->m_NumberEmissionAtoms = emitters;
	this->m_FloodEnergy = energy;
	this->m_StoredEnergy = emitters * hc / (this->m_Emission * 1E-9);
	this->m_FloodMinPower = minPower;
	if (pumpPower > minPower) {
		this->m_FloodTime = -this->m_Lifetime * std::log1p(-minPower / pumpPower);
		this->m_ExcitedFraction = 1;
	}
	else {
		this->m_FloodTime = 0;
		this->m_ExcitedFraction = pumpPower / minPower;
	}
}