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
		std::string name, zEmitter, zHost, index, wavelength, crossSection, lifetime, linewidth, density, source, levels, tuneMin, tuneMax;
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
		std::getline(row, levels, ',');
		std::getline(row, tuneMin, ',');
		std::getline(row, tuneMax, ',');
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
		this->m_Levels = atoi(levels.c_str()) == 3 ? 3 : 4;
		this->m_TuneMin = atof(tuneMin.c_str());
		this->m_TuneMax = atof(tuneMax.c_str());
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
	if (this->m_SaturationIntensity > 0) {
		std::cout << "-----------------LIFETIME AND LINEWIDTH----------------" << std::endl;
		std::cout << "SATURATION INTENSITY: " << this->m_SaturationIntensity << " W/m^2" << std::endl;
		if (this->m_ThresholdPower > 0)
			std::cout << "THRESHOLD PUMP POWER (" << this->m_Levels << " LEVELS): " << this->m_ThresholdPower << " W" << std::endl;
		else if (this->m_ThresholdUnreachable)
			std::cout << "THRESHOLD CANNOT BE REACHED, TOO FEW EMITTERS FOR THE MIRROR LOSSES" << std::endl;
		if (this->m_LinewidthWavelength > 0) {
			std::cout << "LINEWIDTH IN WAVELENGTH: " << this->m_LinewidthWavelength << " nm" << std::endl;
			std::cout << "SHORTEST PULSE: " << this->m_ShortestPulse << " s" << std::endl;
			std::cout << "COHERENCE LENGTH: " << this->m_CoherenceLength << " m" << std::endl;
			if (this->m_ModeSpacing > 0) {
				std::cout << "LONGITUDINAL MODE SPACING: " << this->m_ModeSpacing << " Hz" << std::endl;
				std::cout << "MODES WITHIN THE LINEWIDTH: " << this->m_Modes << std::endl;
			}
		}
		else
			std::cout << "LINEWIDTH NOT LISTED FOR THIS MATERIAL" << std::endl;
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

void ActiveMedium::M_ComputeLaserProperties() {
	//no results unless everything needed is there
	this->m_SaturationIntensity = this->m_LinewidthWavelength = this->m_ModeSpacing = 0;
	this->m_Modes = this->m_ShortestPulse = this->m_CoherenceLength = this->m_ThresholdPower = 0;
	this->m_ThresholdUnreachable = false;
	if (this->m_EmitterDensity <= 0 || this->m_CrossSection <= 0 || this->m_Lifetime <= 0) {
		std::cout << "THE LASER PROPERTIES NEED A LISTED MATERIAL AND THE MEAN FREE PATH" << std::endl;
		return;
	}
	const double c = 299792458.;//[m/s]
	const double h = 6.62607015E-34;//[J s]
	double wavelength = this->m_Emission * 1E-9;

	//intensity that halves the gain
	this->m_SaturationIntensity = h * c / wavelength / (static_cast<double>(this->m_CrossSection) * this->m_Lifetime);

	if (this->m_Linewidth > 0) {
		double linewidth = this->m_Linewidth * 1E12;//[Hz]
		this->m_LinewidthWavelength = wavelength * wavelength * linewidth / c * 1E9;
		this->m_ShortestPulse = 0.441 / linewidth;//transform limit of a gaussian pulse
		this->m_CoherenceLength = c / linewidth;//order of magnitude, in vacuum
		if (this->m_Length > 0) {//the cavity is taken to be as long as the medium
			this->m_ModeSpacing = c / (2. * this->m_OpticalDensity * this->m_Length);
			this->m_Modes = std::max(1., std::floor(linewidth / this->m_ModeSpacing));
		}
	}

	if (this->m_Length > 0 && this->m_Volume > 0 && this->m_PrimaryPopInversionRadiation > 0) {
		//inversion at which the round trip gain equals the loss through the output mirror
		double inversion = -std::log(static_cast<double>(this->m_Reflection)) / (2. * this->m_CrossSection * this->m_Length);
		if (inversion > this->m_EmitterDensity) {
			this->m_ThresholdUnreachable = true;
			return;
		}
		//a three level system first has to empty half of its ground state
		double excited = this->m_Levels == 3 ? (this->m_EmitterDensity + inversion) / 2. : inversion;
		double pumpPhoton = h * c / (this->m_PrimaryPopInversionRadiation * 1E-9);
		this->m_ThresholdPower = excited * this->m_Volume * pumpPhoton / this->m_Lifetime;
	}
}

std::vector<std::string> ActiveMedium::M_ListMaterials() {
	std::vector<std::string> names;
	std::ifstream in("crossSections.txt", std::ios::in);
	if (!in)
		std::cout << "WARNING: crossSections.txt NOT FOUND" << std::endl;
	std::string line;
	while (std::getline(in, line)) {
		if (!line.empty() && line[0] != '#')
			names.push_back(line.substr(0, line.find(',')));
	}
	return names;
}

bool ActiveMedium::M_TunedLine(double wavelength, OutputLine& line) const {
	if (!this->M_IsTunable() || wavelength < this->m_TuneMin || wavelength > this->m_TuneMax)
		return false;
	//lorentzian line shape around the listed peak
	const double c = 299792458.;
	double detuning = std::fabs(c / (wavelength * 1E-9) - c / (this->m_Emission * 1E-9));//[Hz]
	double shape = this->m_Linewidth > 0 ? 1 / (1 + std::pow(2 * detuning / (this->m_Linewidth * 1E12), 2)) : 1;
	line.wavelength = wavelength;
	line.crossSection = this->m_CrossSection * shape;
	return true;
}

std::vector<OutputLine> ActiveMedium::M_OutputLines(double pumpWavelength) const {
	std::vector<OutputLine> lines = { { this->m_Emission, this->m_CrossSection } };//the main line

	std::ifstream in("laserLines.txt", std::ios::in);
	if (!in)
		std::cout << "WARNING: laserLines.txt NOT FOUND, ONLY THE MAIN LINE IS OFFERED" << std::endl;
	std::string row;
	while (std::getline(in, row)) {
		if (row.empty() || row[0] == '#')
			continue;
		std::stringstream fields(row);
		std::string material, wavelength, crossSection;
		std::getline(fields, material, ',');
		std::getline(fields, wavelength, ',');
		std::getline(fields, crossSection, ',');
		if (material == this->m_Material)
			lines.push_back({ atof(wavelength.c_str()), atof(crossSection.c_str()) * 1E-4 });
	}

	if (this->M_IsTunable()) {
		//a round step that gives at most about 15 entries
		double step = 10;
		for (double candidate : { 20., 25., 50. }) {
			if ((this->m_TuneMax - this->m_TuneMin) / step > 15)
				step = candidate;
		}
		OutputLine line;
		for (double wl = std::ceil(this->m_TuneMin / step) * step; wl <= this->m_TuneMax; wl += step) {
			if (std::fabs(wl - this->m_Emission) > 1 && this->M_TunedLine(wl, line))
				lines.push_back(line);
		}
	}

	//a photon cannot come out with more energy than the pump photon had
	lines.erase(std::remove_if(lines.begin(), lines.end(),
		[pumpWavelength](const OutputLine& l) { return l.wavelength <= pumpWavelength; }), lines.end());
	std::sort(lines.begin(), lines.end(),
		[](const OutputLine& a, const OutputLine& b) { return a.wavelength < b.wavelength; });
	return lines;
}

void ActiveMedium::M_SelectLine(const OutputLine& line) {
	this->m_Emission = line.wavelength;
	this->m_CrossSection = line.crossSection;
	this->m_MeanFreePath = 1. / (static_cast<double>(this->m_EmitterDensity) * line.crossSection);
	this->m_MeanFreeTime = this->m_MeanFreePath * this->m_OpticalDensity / 299792458.;
}

LaserOutput ActiveMedium::M_ComputeOutput(double pumpPower, double absorbedFraction, double reflection, double internalLoss) const {
	LaserOutput out;
	out.crossSection = this->m_CrossSection * 1E4;
	out.lifetime = this->m_Lifetime;
	out.levels = this->m_Levels;
	if (this->m_EmitterDensity <= 0 || this->m_Length <= 0 || this->m_Volume <= 0 || this->m_PrimaryPopInversionRadiation <= 0
		|| this->m_CrossSection <= 0 || this->m_Lifetime <= 0 || absorbedFraction <= 0 || reflection <= 0 || reflection >= 1)
		return out;

	const double c = 299792458.;
	const double h = 6.62607015E-34;
	double pumpWavelength = this->m_PrimaryPopInversionRadiation * 1E-9;
	double wavelength = this->m_Emission * 1E-9;

	double coupling = -std::log(reflection);//useful loss through the output mirror
	double totalLoss = coupling + internalLoss;//per round trip
	double inversion = totalLoss / (2. * this->m_CrossSection * this->m_Length);
	out.reachable = inversion <= this->m_EmitterDensity;
	out.slopeEfficiency = absorbedFraction * (pumpWavelength / wavelength) * (coupling / totalLoss);

	//emitters excited per second and volume
	double pumpRate = pumpPower * absorbedFraction / (h * c / pumpWavelength) / this->m_Volume;
	//without lasing they only decay spontaneously, and no more than all of them can be excited
	double upper = std::min(pumpRate * this->m_Lifetime, static_cast<double>(this->m_EmitterDensity));
	out.thresholdInversion = inversion;
	out.pumpedInversion = this->m_Levels == 3 ? 2 * upper - this->m_EmitterDensity : upper;
	out.gainCoefficient = this->m_CrossSection * out.pumpedInversion;
	out.singlePassGain = std::exp(out.gainCoefficient * this->m_Length);
	out.spontaneousRate = upper * this->m_Volume / this->m_Lifetime;
	if (!out.reachable)
		return out;

	double excited = this->m_Levels == 3 ? (this->m_EmitterDensity + inversion) / 2. : inversion;
	out.thresholdPower = excited * this->m_Volume * h * c / pumpWavelength / this->m_Lifetime / absorbedFraction;
	out.power = std::max(0., out.slopeEfficiency * (pumpPower - out.thresholdPower));
	out.photonsPerSecond = out.power / (h * c / wavelength);
	if (out.power > 0) {
		//while lasing the upper level is held at its threshold value, the rest of the pumping goes into stimulated emission
		out.spontaneousRate = excited * this->m_Volume / this->m_Lifetime;
		out.stimulatedRate = pumpRate * this->m_Volume - out.spontaneousRate;
	}
	out.intensity = out.power / (this->m_Volume / this->m_Length);
	return out;
}

std::vector<std::pair<double, double>> ActiveMedium::M_AbsorptionBands() const {
	std::vector<std::pair<double, double>> bands;
	std::ifstream in("absorptionBands.txt", std::ios::in);
	if (!in)
		std::cout << "WARNING: absorptionBands.txt NOT FOUND" << std::endl;
	std::string row;
	while (std::getline(in, row)) {
		if (row.empty() || row[0] == '#')
			continue;
		std::stringstream fields(row);
		std::string material, from, to;
		std::getline(fields, material, ',');
		std::getline(fields, from, ',');
		std::getline(fields, to, ',');
		if (material == this->m_Material)
			bands.push_back({ atof(from.c_str()), atof(to.c_str()) });
	}
	return bands;
}
