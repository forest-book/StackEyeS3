#include "DefaultEyeStyle.h"

void DefaultEyeStyle::render(M5Canvas& c, const EyeFrame& f) const {
  eyestyle::drawSclera(c, f);
  eyestyle::drawPupil(c, f);
  eyestyle::drawUpperLid(c, f);
  eyestyle::drawLowerLid(c, f);
}
