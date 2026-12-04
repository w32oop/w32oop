#include "./Font.hpp"

bool w32oop::ui::Font::validate_configuration() const noexcept {
	if (!configuration.size || configuration.name.empty()) return false;
	if (configuration.weight < 0 || configuration.weight > 1000) return false;
	return true;
}

void w32oop::ui::Font::update(bool forceCreate) {
	if (!forceCreate && !now_valid()) {
		// did not create, and no forceCreate present, skip create
		return;
	}
	if (!validate_configuration()) throw exceptions::invalid_font_exception();
	_font = CreateFontW(
		(int)(-configuration.size * _scale_factor - 0.5f), 0, 0, 0,
		configuration.weight,
		configuration.italic ? 1 : 0,
		configuration.underline ? 1 : 0,
		configuration.strike ? 1 : 0,
		configuration.charset,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		configuration.quality,
		configuration.pitch_and_family,
		configuration.name.c_str());
	if (!_font.is_valid()) throw exceptions::font_creation_failure_exception();
}
