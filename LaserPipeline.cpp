#define NOMINMAX
#include <windows.h>
#include <io.h>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <vector>
#include <algorithm>
#include <cmath>

#include "ActiveMedium.h"
#include "ExternalSource.h"
#include "LaserPipeline.h"
#include "SpectrumPlotter.h"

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

	//true if the output is a console that understands colour codes, false when redirected
	bool enableColour() {
		HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
		DWORD mode = 0;
		return _isatty(_fileno(stdout)) && GetConsoleMode(console, &mode)
			&& SetConsoleMode(console, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	}

	int consoleWidth() {//100 when the output is redirected
		CONSOLE_SCREEN_BUFFER_INFO info;
		if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
			return info.srWindow.Right - info.srWindow.Left;//one short of the window so that no line wraps
		return 100;
	}

	bool isVisible(double wavelength) {//[nm]
		return wavelength >= 380 && wavelength <= 750;
	}

	struct Absorber {
		std::string name;
		double share;//part of the pump power it can absorb and use
		double merit;//cross section times lifetime
		double emission;//main line [nm]
	};

	//the media that absorb this pump, best first; a single line pump has source == nullptr
	std::vector<Absorber> rankAbsorbers(const ExternalSource* source, double pumpWavelength) {
		std::vector<Absorber> ranking;
		for (const auto& name : ActiveMedium::M_ListMaterials()) {
			ActiveMedium medium(name);
			const auto bands = medium.M_AbsorptionBands();
			const auto lines = medium.M_OutputLines(0);
			if (bands.empty() || lines.empty())
				continue;
			const double longest = lines.back().wavelength;//light beyond it is of no use
			double share = 0;
			for (const auto& band : bands) {
				if (source) {
					double fraction = 0, mean = 0;
					source->M_Portion(band.first, std::min(band.second, longest), fraction, mean);
					share += fraction;
				}
				else if (pumpWavelength >= band.first && pumpWavelength <= band.second && pumpWavelength < longest)
					share = 1;
			}
			if (share > 1E-6)
				ranking.push_back({ name, share, medium.M_GetMeritFigure(), medium.M_GetEmissionWavelength() });
		}
		//most absorbed first, equal shares (to 0.1 %) by the lowest threshold
		std::sort(ranking.begin(), ranking.end(), [](const Absorber& a, const Absorber& b) {
			long first = std::lround(a.share * 1000), second = std::lround(b.share * 1000);
			return first != second ? first > second : a.merit > b.merit;
		});
		return ranking;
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
	std::string type;
	while (type != "line" && type != "band" && type != "gaussian" && type != "blackbody") {
		type = ask("  spectrum: line, band, gaussian or blackbody", "line");
		if (!std::cin)
			break;
	}
	std::unique_ptr<ExternalSource> source;//only for the continuous spectra
	double pumpWavelength = 0;//of a single line pump
	if (type == "band") {
		double from = askNumber("  from [nm]", "400", 0, 100000);
		double to = askNumber("  to [nm]", "900", from, 100000);
		source = std::make_unique<ExternalSource>(PumpShape::Band, from, to);
	}
	else if (type == "gaussian") {
		double centre = askNumber("  centre [nm]", "808", 0, 100000);
		double fwhm = askNumber("  full width at half maximum [nm]", "30", 0, 100000);
		source = std::make_unique<ExternalSource>(PumpShape::Gaussian, centre, fwhm);
	}
	else if (type == "blackbody")
		source = std::make_unique<ExternalSource>(PumpShape::Blackbody, askNumber("  temperature [K]", "6000", 300, 100000));
	else
		pumpWavelength = askNumber("  wavelength [nm]", "808", 0, any);
	double pumpPower = askNumber("  power [W]", "100", 0, any);
	double absorbed = askNumber(source ? "  absorbed fraction inside the absorption bands (0 to 1)" : "  absorbed fraction (0 to 1)", "0.9", 0, 1);

	std::cout << "ACTIVE MEDIUM" << std::endl;
	std::vector<Absorber> best5 = rankAbsorbers(source.get(), pumpWavelength);
	if (best5.size() > 5)
		best5.resize(5);
	if (best5.empty())
		std::cout << "  no listed absorption band takes this pump" << std::endl;
	else {
		std::printf("  best absorbers for this pump:\n  %3s  %-18s  %14s  %12s\n", "#", "material", "pump absorbed", "emits [nm]");
		for (std::size_t i = 0; i < best5.size(); ++i)
			std::printf("  %3zu  %-18s  %12s %%  %12s\n", i + 1, best5[i].name.c_str(), number(best5[i].share * 100).c_str(), number(best5[i].emission).c_str());
		std::fflush(stdout);
	}
	std::unique_ptr<ActiveMedium> medium;
	std::string name;
	while (!medium) {
		name = ask("  number, material name, or list", best5.empty() ? "Nd:YAG" : "1");
		for (std::size_t i = 0; i < best5.size(); ++i) {
			if (name == std::to_string(i + 1))
				name = best5[i].name;
		}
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
	if (!source) {//a single line is taken as absorbed, but say so if the listed bands disagree
		bool inside = false;
		for (const auto& band : medium->M_AbsorptionBands())
			inside = inside || (pumpWavelength >= band.first && pumpWavelength <= band.second);
		if (!inside)
			std::cout << "  note: " << pumpWavelength << " nm is outside the listed absorption bands of " << name << std::endl;
	}
	double density = askNumber("  emitter density [per thousand]", "10", 0, 1000);
	double length = askNumber("  length [m]", "0.1", 0, any);
	double radius = askNumber("  radius [m]", "0.002", 0, any);

	std::cout << "RESONATOR AND FILTER" << std::endl;
	double reflection = askNumber("  output mirror reflectivity (0 to 1)", "0.95", 0, 0.999999);
	double loss = askNumber("  other round trip loss (0 to 1)", "0.02", -1E-12, 1);
	medium->M_SetMeanFreePath(static_cast<float>(density));
	medium->M_SetLength(static_cast<float>(length));
	medium->M_SetRadius(static_cast<float>(radius));
	medium->M_ComputeVolume();

	//a continuous pump only counts inside the absorption bands of the medium
	std::vector<std::pair<double, double>> bands;
	double shortest = pumpWavelength;//no line below this can lase
	if (source) {
		bands = medium->M_AbsorptionBands();
		shortest = 0;
		for (const auto& band : bands) {
			double fraction = 0, mean = 0;
			source->M_Portion(band.first, band.second, fraction, mean);
			if (fraction > 1E-6 && (shortest == 0 || mean < shortest))
				shortest = mean;
		}
		if (shortest == 0) {
			std::cout << std::endl << (bands.empty() ? "no absorption bands are listed for " + name : "the pump has no light in the absorption bands of " + name)
				<< std::endl;
			return EXIT_FAILURE;
		}
	}
	//the part of the pump that can feed a line, and the mean wavelength of that part
	auto feed = [&](double lineWavelength, double& share, double& mean) {
		share = 1;
		mean = pumpWavelength;
		if (!source)
			return;
		share = mean = 0;
		for (const auto& band : bands) {
			double fraction = 0, wavelength = 0;
			source->M_Portion(band.first, std::min(band.second, lineWavelength), fraction, wavelength);
			share += fraction;
			mean += fraction * wavelength;
		}
		if (share > 0)
			mean /= share;
	};
	auto compute = [&](const OutputLine& line) {
		double share = 0, mean = 0;
		feed(line.wavelength, share, mean);
		medium->M_SelectLine(line);
		medium->M_SetIncomingRadiation(static_cast<float>(mean));
		return medium->M_ComputeOutput(pumpPower, absorbed * share, reflection, loss);
	};

	std::vector<OutputLine> lines = medium->M_OutputLines(shortest);
	if (lines.empty()) {
		std::cout << std::endl << name << " has no line with a longer wavelength than the " << pumpWavelength
			<< " nm pump, choose a shorter pump wavelength" << std::endl;
		return EXIT_FAILURE;
	}

	//the spectrum of this setup, with the beam each line would give
	std::vector<LaserOutput> outputs;
	std::size_t best = 0;
	for (const auto& line : lines) {
		outputs.push_back(compute(line));
		const LaserOutput& latest = outputs.back();
		const LaserOutput& top = outputs[best];
		if (latest.power > top.power || (latest.power == top.power && latest.crossSection > top.crossSection))
			best = outputs.size() - 1;
	}
	const bool colour = enableColour();
	std::printf("\nAVAILABLE WAVELENGTHS\n");
	std::printf("  %3s  %15s  %18s  %13s  %12s\n", "#", "wavelength [nm]", "cross section cm^2", "threshold [W]", "output [W]");
	for (std::size_t i = 0; i < lines.size(); ++i) {
		const bool green = colour && isVisible(lines[i].wavelength);
		std::printf("%s  %3zu  %15s  %18s  %13s  %12s%s\n", green ? "\x1b[32m" : "", i + 1, number(lines[i].wavelength).c_str(), number(outputs[i].crossSection).c_str(),
			outputs[i].reachable ? number(outputs[i].thresholdPower).c_str() : "-", number(outputs[i].power).c_str(), green ? "\x1b[0m" : "");
	}
	if (colour)
		std::cout << "  \x1b[32mgreen\x1b[0m: visible light (380 to 750 nm)" << std::endl;
	std::vector<SpectralLine> spectrum;
	for (std::size_t i = 0; i < lines.size(); ++i)
		spectrum.push_back({ lines[i].wavelength, outputs[i].power });
	std::cout << std::endl << SpectrumPlotter("output power [W] against wavelength [nm]", spectrum).M_Render(consoleWidth(), 16, colour);
	if (medium->M_IsTunable())
		std::cout << "  tunable: you can also type any wavelength of the range in nm" << std::endl;

	OutputLine chosen;
	while (true) {
		std::string answer = ask("choose a line", std::to_string(best + 1));
		char* end = nullptr;
		double value = std::strtod(answer.c_str(), &end);
		bool isNumber = end != answer.c_str() && *end == '\0';
		if (isNumber && value >= 1 && value <= lines.size() && value == static_cast<std::size_t>(value)) {
			chosen = lines[static_cast<std::size_t>(value) - 1];
			break;
		}
		if (isNumber && value > shortest && medium->M_IsTunable()) {
			//tuning is relative to the main line, so start from a fresh copy of the material
			if (ActiveMedium(name).M_TunedLine(value, chosen))
				break;
		}
		std::cout << "  please give a number from the list" << std::endl;
		if (!std::cin)
			return EXIT_FAILURE;
	}
	double wanted = chosen.wavelength;
	LaserOutput out = compute(chosen);
	double share = 0, meanWavelength = 0;
	feed(wanted, share, meanWavelength);

	std::printf("\n");
	section("PUMP");
	if (source) {
		row("spectrum", type);
		row("power", number(pumpPower), "W");
		row("share inside absorption bands", number(share * 100), "%");
		row("mean absorbed wavelength", number(meanWavelength), "nm");
	}
	else {
		row("wavelength", number(pumpWavelength), "nm");
		row("power", number(pumpPower), "W");
	}
	row("absorbed power", number(pumpPower * absorbed * share), "W");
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
	section("POPULATION INVERSION");
	row("needed for threshold", number(out.thresholdInversion), "1/m^3");
	row("pumped, without lasing", number(out.pumpedInversion), "1/m^3");
	row("small signal gain", number(out.gainCoefficient), "1/m");
	row("gain per pass", number(out.singlePassGain), "x");
	section("EMISSION IN THE MEDIUM");
	row("stimulated", number(out.stimulatedRate), "1/s");
	row("spontaneous", number(out.spontaneousRate), "1/s");
	double emitted = out.stimulatedRate + out.spontaneousRate;
	row("stimulated share", number(emitted > 0 ? out.stimulatedRate / emitted * 100 : 0), "%");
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

int runLaserDesign(int argc, char* argv[]) {
	double wanted = 0;
	if (argc > 2) {
		char* end = nullptr;
		wanted = std::strtod(argv[2], &end);
		if (argc > 3 || end == argv[2] || *end != '\0' || wanted <= 0) {
			std::cout << "usage: LASERproject design [wavelength_nm]" << std::endl;
			return EXIT_FAILURE;
		}
	}
	else
		wanted = askNumber("needed laser wavelength [nm]", "1064", 0, 1E12);

	//every medium is compared with the same rod and resonator
	const float density = 10, length = 0.1f, radius = 0.002f;
	const double absorbed = 0.9, reflection = 0.95, loss = 0.02;

	struct Design {
		std::string name, bands;
		double line, pump, threshold;//[nm], [nm], [W], threshold 0 if not reachable
	};
	std::vector<Design> designs;
	std::vector<std::string> unpumped;//can emit it, but no optical pump is listed
	std::string nearestName;
	double nearest = 0;

	for (const auto& name : ActiveMedium::M_ListMaterials()) {
		ActiveMedium medium(name);
		//is there a line close enough to the needed wavelength?
		OutputLine chosen;
		bool found = medium.M_TunedLine(wanted, chosen);
		for (const auto& line : medium.M_OutputLines(0)) {
			if (std::fabs(line.wavelength - wanted) < std::fabs(nearest - wanted) || nearest == 0) {
				nearest = line.wavelength;
				nearestName = name;
			}
			//half a linewidth, but at least 1 nm
			double tolerance = std::max(1., line.wavelength * line.wavelength * medium.M_GetLinewidth() * 1E12 / 299792458. * 1E-9 / 2);
			if (!medium.M_IsTunable() && std::fabs(line.wavelength - wanted) <= tolerance
				&& (!found || std::fabs(line.wavelength - wanted) < std::fabs(chosen.wavelength - wanted))) {
				chosen = line;
				found = true;
			}
		}
		if (!found)
			continue;

		//the pump band closest to the laser wavelength wastes the least energy
		std::string bands;
		double pump = 0;
		for (const auto& band : medium.M_AbsorptionBands()) {
			if (band.first >= chosen.wavelength)
				continue;
			bands += (bands.empty() ? "" : ", ") + number(band.first) + "-" + number(std::min(band.second, chosen.wavelength));
			pump = std::max(pump, (band.first + std::min(band.second, chosen.wavelength)) / 2);
		}
		if (pump == 0) {
			unpumped.push_back(name);
			continue;
		}

		medium.M_SetMeanFreePath(density);
		medium.M_SetLength(length);
		medium.M_SetRadius(radius);
		medium.M_ComputeVolume();
		medium.M_SelectLine(chosen);
		medium.M_SetIncomingRadiation(static_cast<float>(pump));
		LaserOutput out = medium.M_ComputeOutput(0, absorbed, reflection, loss);
		designs.push_back({ name, bands, chosen.wavelength, pump, out.reachable ? out.thresholdPower : 0 });
	}

	if (designs.empty() && unpumped.empty()) {
		std::cout << "no listed medium gives " << wanted << " nm, the nearest is " << nearestName << " at " << number(nearest) << " nm" << std::endl;
		return EXIT_FAILURE;
	}

	//lowest threshold first, the unreachable ones last
	std::sort(designs.begin(), designs.end(), [](const Design& a, const Design& b) {
		if ((a.threshold > 0) != (b.threshold > 0))
			return a.threshold > 0;
		return a.threshold < b.threshold;
	});
	std::printf("\nWAYS TO GET %s nm\n", number(wanted).c_str());
	if (!designs.empty())
		std::printf("  %-18s  %9s  %14s  %13s  %s\n", "active medium", "line [nm]", "pump with [nm]", "threshold [W]", "pump light must contain [nm]");
	for (const auto& d : designs) {
		std::printf("  %-18s  %9s  %14s  %13s  %s\n", d.name.c_str(), number(d.line).c_str(), number(d.pump).c_str(),
			d.threshold > 0 ? number(d.threshold).c_str() : "-", d.bands.c_str());
	}
	for (const auto& name : unpumped)
		std::printf("  %-18s  no optical pump listed (electrically pumped or no absorption band below the line)\n", name.c_str());
	if (!designs.empty()) {
		std::printf("thresholds are for a rod of %g m length and %g m radius, %g per thousand, %g output mirror\n", length, radius, density, reflection);
		std::cout << "run \"LASERproject laser\" with one of these to get the output power" << std::endl;
	}
	return EXIT_SUCCESS;
}
