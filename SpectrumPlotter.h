#pragma once

#include <string>
#include <vector>

struct SpectralLine {
	double wavelength;//[nm]
	double intensity;//relative intensity from the data file, 0 if not listed
};

class SpectrumPlotter {
private:
	std::string m_Title;
	std::vector<SpectralLine> m_Lines;//only the lines inside the plotted range
	double m_Min = 0;//[nm]
	double m_Max = 0;//[nm]

public:
	//symbol like "Yb", ion is the spectrum number (1 = neutral, 0 = all), a zero range means "fit to the data"
	SpectrumPlotter(const std::string& symbol, int ion = 0, double minWl = 0, double maxWl = 0);
	bool M_Empty() const { return this->m_Lines.empty(); }
	std::string M_Render(int width, int height) const;//the plot as text, fitted to width x height characters
	void M_Show() const;//draws in the terminal and redraws on resize until q or Esc; prints once if the output is redirected
};

int runPlotCommand(int argc, char* argv[]);//handles: plot <symbol> [ion] [min_nm max_nm]
