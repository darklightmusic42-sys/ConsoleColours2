#include "BussColorsIR.h"
#include <cstdio>
#include <complex>
#include <cmath>
int main(){
  const char* n[8]={"Dark","Rock","Lush","Vibe","Holo","Punch","Steel","Tube"};
  double fr[]={50,100,250,500,1000,2000,4000,6000,8000,10000,14000,18000,21000};
  printf("static IR magnitude dB (44.1k)   Hz:"); for(double f:fr) printf("%7.0f",f); printf("\n");
  for(int m=0;m<8;m++){ printf("%-6s                         ",n[m]);
    for(double f:fr){ std::complex<double> h(1,0); for(int k=0;k<33;k++) h+=cc::kBcIR[m][0][k]*std::polar(1.0,-2*M_PI*f*(k+1)/44100.0);
      printf("%7.1f",20*std::log10(std::abs(h))); } printf("\n"); }
}
