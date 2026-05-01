# Performance Evaluation of OneWeb LEO Satellite Communication Between User Terminal and Gateway Ground Station Using ns-3

This ns-3 scenario models **gateway-based OneWeb-like routing** (no inter-satellite forwarding in the baseline path):

`User Terminal -> LEO Satellite -> Gateway Ground Station -> Internet Server`

## Topology and scale (1000+ nodes)

Default node counts:

- User terminals: 900
- Attackers: 80
- Gateway stations: 20
- LEO satellites: 24
- Internet servers: 4
- Total: 1028

## OneWeb-like assumptions

- LEO altitude abstraction: 1200 km
- Near polar inclination abstraction target: 87.9 degrees
- Minimum elevation threshold target: 10 degrees
- Satellite velocity abstraction: 7.1 km/s
- Orbit period reference: ~109 minutes

## Attack scenarios

`--attackType=`

- `none`
- `udp` (UDP flood)
- `tcp` (TCP flood via bulk send)
- `icmp` (ICMP flood via V4Ping)
- `blackhole` (simplified blackhole behavior)
- `ddos` (distributed UDP flood)
- `combined` (DDoS + blackhole behavior)

## Routing modes

`--routing=`

- `AODV`
- `OLSR`
- `DSDV`
- `DSR`
- `STATIC`

## Metrics collected

- Throughput
- End-to-end delay
- Packet loss
- Jitter
- Packet delivery ratio
- XML flow record (`oneweb-attack-flowmon.xml`)

## Example

```bash
./ns3 run "scratch/oneweb_leo_attack_simulation.cc --routing=AODV --attackType=ddos --simTime=300"
```

## Suggested experiment plan

1. Normal traffic baseline (`attackType=none`)
2. UDP DDoS (`attackType=ddos`)
3. TCP flood (`attackType=tcp`)
4. ICMP flood (`attackType=icmp`)
5. Blackhole (`attackType=blackhole`)
6. Combined attack (`attackType=combined`)

Compare routing protocols across all scenarios.
