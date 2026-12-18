#!/bin/zsh
# Sums the STATS lines of `./simulate -stats` (one per faction every 100 years) per year:
# cities, population, units, average techs and factions with a city.
#   zsh tools/aistats.sh statsfile [all|even|odd]
# even/odd: with `./simulate -versus` the odd faction ids play the old AI (ai.cpp), the even ones Mira's.
# Example: ./simulate -seed 1 -stats -versus | grep "^STATS" > tmp/vs.log; zsh tools/aistats.sh tmp/vs.log even
f=$1; par=${2:-all}
for y in -3500 -3000 -2000 -1000 0 1000 1900; do
    awk -v y=$y -v par=$par '$3==y && (par=="all" || (par=="even" && $5%2==0) || (par=="odd" && $5%2==1)) {c+=$8; p+=$10; u+=$12; t+=$14; n++; if($8>0) alive++} END {if(n) printf "year %6d  cities %3d pop %4d units %4d avg techs %.1f alive %d/%d\n", y, c,p,u,t/n, alive, n}' $f
done
