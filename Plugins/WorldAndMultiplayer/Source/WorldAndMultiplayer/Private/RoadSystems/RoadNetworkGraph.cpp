#include "RoadSystems/RoadNetworkGraph.h"
#include "Algo/Reverse.h"

int32 URoadNetworkGraph::AddNode(const FVector& Position, bool bBridgeOrTunnel, bool bHiddenShortcut)
{
    FRoadNode Node;
    Node.NodeId = Nodes.Num();
    Node.WorldPosition = Position;
    Node.bIsBridgeOrTunnel = bBridgeOrTunnel;
    Node.bIsHiddenShortcut = bHiddenShortcut;
    Nodes.Add(Node);
    Adjacency.FindOrAdd(Node.NodeId);
    return Node.NodeId;
}

int32 URoadNetworkGraph::AddSegment(int32 StartNodeId, int32 EndNodeId, int32 LaneCount, float SpeedLimitKmh, ERoadSurfaceType Surface)
{
    if (!Nodes.IsValidIndex(StartNodeId) || !Nodes.IsValidIndex(EndNodeId)) return -1;

    FRoadSegment Seg;
    Seg.SegmentId = Segments.Num();
    Seg.StartNodeId = StartNodeId;
    Seg.EndNodeId = EndNodeId;
    Seg.LaneCount = LaneCount;
    Seg.SpeedLimitKmh = SpeedLimitKmh;
    Seg.SurfaceType = Surface;
    Seg.LengthMeters = FVector::Dist(Nodes[StartNodeId].WorldPosition, Nodes[EndNodeId].WorldPosition) / 100.0f;

    Segments.Add(Seg);
    Adjacency.FindOrAdd(StartNodeId).Add(Seg.SegmentId);
    Adjacency.FindOrAdd(EndNodeId).Add(Seg.SegmentId);
    return Seg.SegmentId;
}

int32 URoadNetworkGraph::FindNearestNode(const FVector& WorldLocation) const
{
    int32 BestId = -1;
    float BestDistSq = MAX_flt;
    for (const FRoadNode& Node : Nodes)
    {
        const float D2 = FVector::DistSquared(WorldLocation, Node.WorldPosition);
        if (D2 < BestDistSq)
        {
            BestDistSq = D2;
            BestId = Node.NodeId;
        }
    }
    return BestId;
}

bool URoadNetworkGraph::ComputeShortestPath(int32 StartNodeId, int32 GoalNodeId, TArray<FVector>& OutWaypoints, float& OutTotalDistanceMeters) const
{
    OutWaypoints.Empty();
    OutTotalDistanceMeters = 0.0f;
    if (!Nodes.IsValidIndex(StartNodeId) || !Nodes.IsValidIndex(GoalNodeId)) return false;

    const int32 N = Nodes.Num();
    TArray<float> Dist;
    TArray<int32> Prev;
    TArray<bool> Visited;
    Dist.Init(MAX_flt, N);
    Prev.Init(-1, N);
    Visited.Init(false, N);

    Dist[StartNodeId] = 0.0f;

    for (int32 Iter = 0; Iter < N; ++Iter)
    {
        int32 U = -1;
        float BestD = MAX_flt;
        for (int32 i = 0; i < N; ++i)
        {
            if (!Visited[i] && Dist[i] < BestD)
            {
                BestD = Dist[i];
                U = i;
            }
        }
        if (U == -1 || U == GoalNodeId) break;
        Visited[U] = true;

        if (const TArray<int32>* EdgeList = Adjacency.Find(U))
        {
            for (int32 SegId : *EdgeList)
            {
                const FRoadSegment& Seg = Segments[SegId];
                const int32 V = (Seg.StartNodeId == U) ? Seg.EndNodeId : Seg.StartNodeId;
                const float Alt = Dist[U] + Seg.LengthMeters;
                if (Alt < Dist[V])
                {
                    Dist[V] = Alt;
                    Prev[V] = U;
                }
            }
        }
    }

    if (Dist[GoalNodeId] >= MAX_flt * 0.5f) return false;

    OutTotalDistanceMeters = Dist[GoalNodeId];
    for (int32 Cur = GoalNodeId; Cur != -1; Cur = Prev[Cur])
    {
        OutWaypoints.Add(Nodes[Cur].WorldPosition);
    }
    Algo::Reverse(OutWaypoints);
    return true;
}
