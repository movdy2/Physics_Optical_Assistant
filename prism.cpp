#include "Spectrum.h"
#include <cstdio>
using namespace phy104;
int main(){
  const double w[]={700,620,580,540,490,450,400};
  for(double nm: w){ Rgb c=Spectrum::wavelengthToRgb(nm);
    std::printf("%3.0f nm  %s   rgb=(%3.0f,%3.0f,%3.0f)\n",nm,c.hex().c_str(),c.r*255,c.g*255,c.b*255); }
}
