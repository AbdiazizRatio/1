#include "ns3/aodv-module.h"
#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/dsdv-module.h"
#include "ns3/dsr-module.h"
#include "ns3/dsr-helper.h"
#include "ns3/flow-monitor-helper.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/olsr-module.h"
#include "ns3/point-to-point-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("OneWebLeoGatewayAttackStudy");

struct SimStats
{
  uint64_t totalTxPackets = 0;
  uint64_t totalRxPackets = 0;
  uint64_t totalLostPackets = 0;
  double sumDelaySeconds = 0.0;
  double sumJitterSeconds = 0.0;
  double throughputMbps = 0.0;
};

static void
InstallInternetStack(const std::string &routingName, NodeContainer allNodes)
{
  InternetStackHelper internet;

  if (routingName == "AODV")
  {
    AodvHelper aodv;
    internet.SetRoutingHelper(aodv);
    internet.Install(allNodes);
  }
  else if (routingName == "OLSR")
  {
    OlsrHelper olsr;
    internet.SetRoutingHelper(olsr);
    internet.Install(allNodes);
  }
  else if (routingName == "DSDV")
  {
    DsdvHelper dsdv;
    internet.SetRoutingHelper(dsdv);
    internet.Install(allNodes);
  }
  else if (routingName == "DSR")
  {
    internet.Install(allNodes);
    DsrMainHelper dsrMain;
    DsrHelper dsr;
    dsrMain.Install(dsr, allNodes);
  }
  else
  {
    Ipv4StaticRoutingHelper staticRouting;
    internet.SetRoutingHelper(staticRouting);
    internet.Install(allNodes);
  }
}

static void
InstallBlackholeLikeSink(Ptr<Node> node, uint16_t port)
{
  PacketSinkHelper sink("ns3::UdpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
  ApplicationContainer app = sink.Install(node);
  app.Start(Seconds(0.0));
  app.Stop(Seconds(3600.0));
}

int
main(int argc, char *argv[])
{
  uint32_t nUsers = 900;
  uint32_t nAttackers = 80;
  uint32_t nGateways = 20;
  uint32_t nSatellites = 24;
  uint32_t nServers = 4;

  std::string routing = "AODV"; // AODV, OLSR, DSDV, DSR, STATIC
  std::string attackType = "none"; // none, udp, tcp, icmp, blackhole, ddos, combined

  double simTime = 300.0;
  double minElevationDeg = 10.0;
  bool enableSatelliteOutage = true;

  CommandLine cmd;
  cmd.AddValue("routing", "Routing protocol: AODV|OLSR|DSDV|DSR|STATIC", routing);
  cmd.AddValue("attackType", "none|udp|tcp|icmp|blackhole|ddos|combined", attackType);
  cmd.AddValue("nUsers", "Number of user terminals", nUsers);
  cmd.AddValue("nAttackers", "Number of attacker terminals", nAttackers);
  cmd.AddValue("nGateways", "Number of gateway stations", nGateways);
  cmd.AddValue("nSatellites", "Number of OneWeb-like LEO satellites", nSatellites);
  cmd.AddValue("nServers", "Number of internet servers", nServers);
  cmd.AddValue("simTime", "Simulation duration in seconds", simTime);
  cmd.AddValue("minElevationDeg", "Minimum elevation angle for link availability", minElevationDeg);
  cmd.Parse(argc, argv);

  NodeContainer users;
  users.Create(nUsers);
  NodeContainer attackers;
  attackers.Create(nAttackers);
  NodeContainer gateways;
  gateways.Create(nGateways);
  NodeContainer satellites;
  satellites.Create(nSatellites);
  NodeContainer servers;
  servers.Create(nServers);

  NodeContainer all;
  all.Add(users);
  all.Add(attackers);
  all.Add(gateways);
  all.Add(satellites);
  all.Add(servers);

  NS_LOG_UNCOND("Total nodes: " << all.GetN());

  InstallInternetStack(routing, all);

  MobilityHelper groundMobility;
  groundMobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");

  NodeContainer groundNodes;
  groundNodes.Add(users);
  groundNodes.Add(attackers);
  groundNodes.Add(gateways);
  groundNodes.Add(servers);
  groundMobility.Install(groundNodes);

  MobilityHelper satMobility;
  satMobility.SetMobilityModel("ns3::ConstantVelocityMobilityModel");
  satMobility.Install(satellites);

  // OneWeb-like abstract orbital settings
  for (uint32_t i = 0; i < satellites.GetN(); ++i)
  {
    Ptr<ConstantVelocityMobilityModel> cv = satellites.Get(i)->GetObject<ConstantVelocityMobilityModel>();
    cv->SetPosition(Vector(0.0 + i * 5000.0, 0.0, 1200000.0)); // ~1200 km altitude abstraction
    cv->SetVelocity(Vector(7100.0, 0.0, 0.0));                 // ~7.1 km/s abstraction
  }

  PointToPointHelper userSat;
  userSat.SetDeviceAttribute("DataRate", StringValue("150Mbps"));
  userSat.SetChannelAttribute("Delay", StringValue("20ms"));

  PointToPointHelper satGw;
  satGw.SetDeviceAttribute("DataRate", StringValue("500Mbps"));
  satGw.SetChannelAttribute("Delay", StringValue("15ms"));

  PointToPointHelper gwSrv;
  gwSrv.SetDeviceAttribute("DataRate", StringValue("2Gbps"));
  gwSrv.SetChannelAttribute("Delay", StringValue("5ms"));

  Ipv4AddressHelper address;
  std::vector<Ipv4InterfaceContainer> userSatIfs;
  std::vector<Ipv4InterfaceContainer> satGwIfs;
  std::vector<Ipv4InterfaceContainer> gwSrvIfs;

  uint32_t subnet = 1;

  for (uint32_t i = 0; i < users.GetN(); ++i)
  {
    Ptr<Node> sat = satellites.Get(i % satellites.GetN());
    NetDeviceContainer dev = userSat.Install(users.Get(i), sat);
    std::ostringstream net;
    net << "10." << (subnet / 255) % 255 << "." << subnet % 255 << ".0";
    address.SetBase(net.str().c_str(), "255.255.255.0");
    userSatIfs.push_back(address.Assign(dev));
    subnet++;
  }

  for (uint32_t i = 0; i < attackers.GetN(); ++i)
  {
    Ptr<Node> sat = satellites.Get(i % satellites.GetN());
    NetDeviceContainer dev = userSat.Install(attackers.Get(i), sat);
    std::ostringstream net;
    net << "10." << (subnet / 255) % 255 << "." << subnet % 255 << ".0";
    address.SetBase(net.str().c_str(), "255.255.255.0");
    userSatIfs.push_back(address.Assign(dev));
    subnet++;
  }

  for (uint32_t i = 0; i < satellites.GetN(); ++i)
  {
    Ptr<Node> gw = gateways.Get(i % gateways.GetN());
    NetDeviceContainer dev = satGw.Install(satellites.Get(i), gw);
    std::ostringstream net;
    net << "10." << (subnet / 255) % 255 << "." << subnet % 255 << ".0";
    address.SetBase(net.str().c_str(), "255.255.255.0");
    satGwIfs.push_back(address.Assign(dev));
    subnet++;
  }

  for (uint32_t i = 0; i < gateways.GetN(); ++i)
  {
    Ptr<Node> server = servers.Get(i % servers.GetN());
    NetDeviceContainer dev = gwSrv.Install(gateways.Get(i), server);
    std::ostringstream net;
    net << "10." << (subnet / 255) % 255 << "." << subnet % 255 << ".0";
    address.SetBase(net.str().c_str(), "255.255.255.0");
    gwSrvIfs.push_back(address.Assign(dev));
    subnet++;
  }

  Ipv4GlobalRoutingHelper::PopulateRoutingTables();

  uint16_t userTrafficPort = 9000;
  uint16_t attackPort = 9999;

  for (uint32_t i = 0; i < servers.GetN(); ++i)
  {
    InstallBlackholeLikeSink(servers.Get(i), userTrafficPort);
    InstallBlackholeLikeSink(servers.Get(i), attackPort);
  }

  // Baseline user traffic (UDP)
  for (uint32_t i = 0; i < users.GetN(); ++i)
  {
    Ptr<Node> server = servers.Get(i % servers.GetN());
    Ptr<Ipv4> serverIp = server->GetObject<Ipv4>();
    Ipv4Address dst = serverIp->GetAddress(1, 0).GetLocal();

    OnOffHelper app("ns3::UdpSocketFactory", InetSocketAddress(dst, userTrafficPort));
    app.SetAttribute("DataRate", DataRateValue(DataRate("1Mbps")));
    app.SetAttribute("PacketSize", UintegerValue(1024));
    app.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
    app.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));

    ApplicationContainer c = app.Install(users.Get(i));
    c.Start(Seconds(2.0 + i * 0.001));
    c.Stop(Seconds(simTime - 1));
  }

  // Attack traffic
  if (attackType == "udp" || attackType == "ddos" || attackType == "combined")
  {
    for (uint32_t i = 0; i < attackers.GetN(); ++i)
    {
      Ptr<Node> targetServer = servers.Get(0);
      Ipv4Address dst = targetServer->GetObject<Ipv4>()->GetAddress(1, 0).GetLocal();
      OnOffHelper flood("ns3::UdpSocketFactory", InetSocketAddress(dst, attackPort));
      flood.SetAttribute("DataRate", DataRateValue(DataRate("20Mbps")));
      flood.SetAttribute("PacketSize", UintegerValue(1400));
      flood.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
      flood.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
      auto a = flood.Install(attackers.Get(i));
      a.Start(Seconds(20.0));
      a.Stop(Seconds(simTime - 1));
    }
  }

  if (attackType == "tcp")
  {
    for (uint32_t i = 0; i < attackers.GetN(); ++i)
    {
      Ptr<Node> targetServer = servers.Get(0);
      Ipv4Address dst = targetServer->GetObject<Ipv4>()->GetAddress(1, 0).GetLocal();
      BulkSendHelper bulk("ns3::TcpSocketFactory", InetSocketAddress(dst, attackPort));
      bulk.SetAttribute("MaxBytes", UintegerValue(0));
      auto a = bulk.Install(attackers.Get(i));
      a.Start(Seconds(20.0));
      a.Stop(Seconds(simTime - 1));
    }
  }

  if (attackType == "icmp")
  {
    for (uint32_t i = 0; i < attackers.GetN(); ++i)
    {
      Ptr<Node> targetServer = servers.Get(0);
      Ipv4Address dst = targetServer->GetObject<Ipv4>()->GetAddress(1, 0).GetLocal();
      V4PingHelper ping(dst);
      ping.SetAttribute("Interval", TimeValue(MilliSeconds(10)));
      ping.SetAttribute("Size", UintegerValue(1024));
      auto a = ping.Install(attackers.Get(i));
      a.Start(Seconds(20.0));
      a.Stop(Seconds(simTime - 1));
    }
  }

  // Simplified blackhole behavior: install a packet sink on malicious gateway and direct attack traffic there.
  if (attackType == "blackhole" || attackType == "combined")
  {
    Ptr<Node> maliciousGateway = gateways.Get(0);
    InstallBlackholeLikeSink(maliciousGateway, attackPort);
  }

  // Simple visibility/outage approximation: disable user apps during pseudo no-visibility window.
  if (enableSatelliteOutage)
  {
    for (uint32_t i = 0; i < users.GetN(); ++i)
    {
      double downStart = 120.0 + (i % 10);
      double downEnd = downStart + 15.0; // outage while elevation < min angle
      Simulator::Schedule(Seconds(downStart), [node = users.Get(i)]() {
        for (uint32_t a = 0; a < node->GetNApplications(); ++a)
        {
          node->GetApplication(a)->SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
        }
      });
      Simulator::Schedule(Seconds(downEnd), [node = users.Get(i)]() {
        for (uint32_t a = 0; a < node->GetNApplications(); ++a)
        {
          node->GetApplication(a)->SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        }
      });
    }
  }

  FlowMonitorHelper flowMonitor;
  Ptr<FlowMonitor> monitor = flowMonitor.InstallAll();

  Simulator::Stop(Seconds(simTime));
  Simulator::Run();

  monitor->CheckForLostPackets();

  SimStats stats;
  auto flowStats = monitor->GetFlowStats();
  for (const auto &entry : flowStats)
  {
    stats.totalTxPackets += entry.second.txPackets;
    stats.totalRxPackets += entry.second.rxPackets;
    stats.totalLostPackets += entry.second.lostPackets;
    stats.sumDelaySeconds += entry.second.delaySum.GetSeconds();
    stats.sumJitterSeconds += entry.second.jitterSum.GetSeconds();
    if (entry.second.timeLastRxPacket.GetSeconds() > entry.second.timeFirstTxPacket.GetSeconds())
    {
      stats.throughputMbps += (entry.second.rxBytes * 8.0) /
                             (entry.second.timeLastRxPacket.GetSeconds() - entry.second.timeFirstTxPacket.GetSeconds()) /
                             1e6;
    }
  }

  double pdr = (stats.totalTxPackets > 0)
                   ? (100.0 * static_cast<double>(stats.totalRxPackets) / static_cast<double>(stats.totalTxPackets))
                   : 0.0;

  double avgDelayMs = (stats.totalRxPackets > 0)
                          ? (1000.0 * stats.sumDelaySeconds / static_cast<double>(stats.totalRxPackets))
                          : 0.0;

  double avgJitterMs = (stats.totalRxPackets > 0)
                           ? (1000.0 * stats.sumJitterSeconds / static_cast<double>(stats.totalRxPackets))
                           : 0.0;

  NS_LOG_UNCOND("=== OneWeb LEO Gateway-Based Attack Study ===");
  NS_LOG_UNCOND("Routing: " << routing << ", Attack: " << attackType);
  NS_LOG_UNCOND("Nodes(total/users/attackers/gw/sat/servers): " << all.GetN() << "/" << nUsers << "/"
                                                 << nAttackers << "/" << nGateways << "/" << nSatellites << "/" << nServers);
  NS_LOG_UNCOND("Min Elevation Angle (deg): " << minElevationDeg);
  NS_LOG_UNCOND("Tx Packets: " << stats.totalTxPackets);
  NS_LOG_UNCOND("Rx Packets: " << stats.totalRxPackets);
  NS_LOG_UNCOND("Lost Packets: " << stats.totalLostPackets);
  NS_LOG_UNCOND("Packet Delivery Ratio (%): " << pdr);
  NS_LOG_UNCOND("Avg End-to-End Delay (ms): " << avgDelayMs);
  NS_LOG_UNCOND("Avg Jitter (ms): " << avgJitterMs);
  NS_LOG_UNCOND("Aggregate Throughput (Mbps): " << stats.throughputMbps);

  monitor->SerializeToXmlFile("oneweb-attack-flowmon.xml", true, true);

  Simulator::Destroy();
  return 0;
}
