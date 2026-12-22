#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>

#include "ActiveMedium.h"
#include "LaserPipeline.h"

namespace {
	std::string ask(const std::string& question, const std::string& fallback) {
		std::cout << question << " [" << fallback << "]: " << std::flush;
		std::string answer;
		if (!std::getline(std::cin, answer) || answer.empty())
			return fallback;
		return answer;
	}

	//repeats the question until the answer is a number within (low, high]
	double askNumber(const std::string& question, const std::string& fallback, double low, double high) {
		while (true) {
			std::string answer = ask(question, fallback);
			char* end = nullptr;
			double value = std::strtod(answer.c_str(), &end);
			if (end != answer.c_str() && *end == '\0' && value > low && value <= high)
				return value;
			std::cout << "  please give a number above " << low << " and at most " << high << std::endl;
			if (!std::cin)
				std::exit(EXIT_FAILURE);
		}
	}

	std::string number(double value) {
		char text[32];
		std::snprintf(text, sizeof(text), "%.4g", value);
		return text;
	}

	const char* RULE = "+--------------------------------+------------------+---------+";

	void section(const std::string& title) {
		std::printf("%s\n| %-59s |\n%s\n", RULE, title.c_str(), RULE);
	}

	void row(const char* label, const std::string& value, const char* unit = "") {
		std::printf("| %-30s | %16s | %-7s |\n", label, value.c_str(), unit);
	}
}

int runLaserPipeline() {
	const double any = 1E12;

	std::cout << "PUMP" << std::endl;
	double pumpWavelength = askNumber("  wavelength [nm]", "808", 0, any);
	double pumpPower = askNumber("  power [W]", "100", 0, any);
	double absorbed = askNumber("  absorbed fraction (0 to 1)", "0.9", 0, 1);

	std::cout << "ACTIVE MEDIUM" << std::endl;
	std::unique_ptr<ActiveMedium> medium;
	std::string name;
	while (!medium) {
		name = ask("  material, or list", "Nd:YAG");
		for (const auto& known : ActiveMedium::M_ListMaterials()) {
			if (name == known)
				medium = std::make_unique<ActiveMedium>(name);
			else if (name == "list")
				std::cout << "    " << known << std::endl;
		}
		if (!medium && name != "list")
			std::cout << "  not in crossSections.txt" << std::endl;
		if (!medium && !std::cin)
			return EXIT_FAILURE;
	}
	double density = askNumber("  emitter density [per thousand]", "10", 0, 1000);
	double length = askNumber("  length [m]", "0.1", 0, any);
	double radius = askNumber("  radius [m]", "0.002", 0, any);

	std::cout << "RESONATOR AND FILTER" << std::endl;
	double reflection = askNumber("  output mirror reflectivity (0 to 1)", "0.95", 0, 0.999999);
	double loss = askNumber("  other round trip loss (0 to 1)", "0.02", -1E-12, 1);
	char nominal[32];
	std::snprintf(nominal, sizeof(nominal), "%g", medium->M_GetEmissionWavelength());
	double wanted = askNumber("  needed output wavelength [nm]", nominal, 0, any);

	medium->M_SetMeanFreePath(static_cast<float>(density));
	medium->M_SetLength(static_cast<float>(length));
	medium->M_SetRadius(static_cast<float>(radius));
	medium->M_ComputeVolume();
	medium->M_SetIncomingRadiation(static_cast<float>(pumpWavelength));

	if (!medium->M_SetOutputWavelength(static_cast<float>(wanted))) {
		std::cout << std::endl << name << " cannot give " << wanted << " nm. Materials that can:" << std::endl;
		bool none = true;
		for (const auto& known : ActiveMedium::M_ListMaterials()) {
			ActiveMedium other(known);
			if (other.M_SetOutputWavelength(static_cast<float>(wanted))) {
				std::cout << "    " << known << std::endl;
				none = false;
			}
		}
		if (none)
			std::cout << "    none in crossSections.txt" << std::endl;
		return EXIT_FAILURE;
	}
	if (pumpWavelength >= wanted) {
		std::cout << std::endl << "the pump wavelength must be shorter than the output wavelength" << std::endl;
		return EXIT_FAILURE;
	}

	LaserOutput out = medium->M_ComputeOutput(pumpPower, absorbed, reflection, loss);

	std::printf("\n");
	section("PUMP");
	row("wavelength", number(pumpWavelength), "nm");
	row("power", number(pumpPower), "W");
	row("absorbed power", number(pumpPower * absorbed), "W");
	section("ACTIVE MEDIUM: " + name);
	row("emitter density", number(density), "/1000");
	row("length", number(length), "m");
	row("radius", number(radius), "m");
	row("cross section at this line", number(out.crossSection), "cm^2");
	row("upper state lifetime", number(out.lifetime), "s");
	row("levels", std::to_string(out.levels));
	section("RESONATOR");
	row("output mirror reflectivity", number(reflection));
	row("other round trip loss", number(loss));
	section("LASER BEAM");
	row("wavelength", number(wanted), "nm");
	row("threshold pump power", out.reachable ? number(out.thresholdPower) : "not reachable", out.reachable ? "W" : "");
	row("slope efficiency", number(out.slopeEfficiency * 100), "%");
	row("output power", number(out.power), "W");
	row("overall efficiency", number(out.power / pumpPower * 100), "%");
	row("photons per second", number(out.photonsPerSecond), "1/s");
	row("intensity over the rod face", number(out.intensity), "W/m^2");
	std::printf("%s\n", RULE);
	if (out.reachable && out.power == 0)
		std::cout << "below threshold, no laser beam" << std::endl;
	return EXIT_SUCCESS;
}
