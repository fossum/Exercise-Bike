<#
.SYNOPSIS
    End-to-end trace width and overlap verification for KiCad PCBs.

.DESCRIPTION
    Parses a .kicad_pcb file, builds the layer-aware copper segment graph per net
    (splitting segments at mid-segment T-junctions and bridging layers through
    thru-hole pads and vias), and verifies:
      1. Every required high-current end-to-end path from source pad to destination pad
         meets or exceeds its minimum trace width on every segment along the path
         (widest-bottleneck path check).
      2. No collinear overlapping / backtracking segments exist on the same net and layer.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1
#>
[CmdletBinding()]
param(
    [string]$PcbPath = "hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb"
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

if (-not (Test-Path $PcbPath)) {
    Write-Error "PCB file not found: $PcbPath"
    exit 1
}

$text = Get-Content -Raw -Path $PcbPath
$tol = 0.02 # mm coordinate snap tolerance

function Round-Coord([double]$v) {
    return [math]::Round($v, 3)
}

function Point-Key([string]$layer, [double]$x, [double]$y) {
    return "$layer|$(Round-Coord $x),$(Round-Coord $y)"
}

function Dist2D([double]$x1, [double]$y1, [double]$x2, [double]$y2) {
    $dx = $x2 - $x1
    $dy = $y2 - $y1
    return [math]::Sqrt($dx * $dx + $dy * $dy)
}

# Check whether point (px, py) lies strictly between (x1, y1) and (x2, y2) within tolerance
function Point-On-Segment-Interior([double]$px, [double]$py, [double]$x1, [double]$y1, [double]$x2, [double]$y2, [double]$eps) {
    $segLen = Dist2D $x1 $y1 $x2 $y2
    if ($segLen -le $eps) { return $false }
    $d1 = Dist2D $px $py $x1 $y1
    $d2 = Dist2D $px $py $x2 $y2
    if ($d1 -le $eps -or $d2 -le $eps) { return $false }
    return ([math]::Abs(($d1 + $d2) - $segLen) -le $eps)
}

# 1. Parse footprints and pad world coordinates
$padsByNet = @{}
$padLookup = @{} # "Ref.Pad" -> object

$fpMatches = [regex]::Matches($text, '(?s)\(footprint\s+"([^"]+)"(.*?)\(embedded_fonts')
foreach ($fp in $fpMatches) {
    $body = $fp.Groups[2].Value
    $refMatch = [regex]::Match($body, '\(property\s+"Reference"\s+"([^"]+)"')
    if (-not $refMatch.Success) { continue }
    $ref = $refMatch.Groups[1].Value

    $atMatch = [regex]::Match($body, '\(at\s+([-0-9.]+)\s+([-0-9.]+)(?:\s+([-0-9.]+))?\)')
    if (-not $atMatch.Success) { continue }
    $fx = [double]$atMatch.Groups[1].Value
    $fy = [double]$atMatch.Groups[2].Value
    $frotDeg = if ($atMatch.Groups[3].Success -and $atMatch.Groups[3].Value -ne "") { [double]$atMatch.Groups[3].Value } else { 0.0 }
    # KiCad footprint rotation is counter-clockwise in Y-down screen space:
    # world_x = fx + lx*cos(theta) + ly*sin(theta)
    # world_y = fy - lx*sin(theta) + ly*cos(theta)
    $rad = $frotDeg * [math]::PI / 180.0
    $cosR = [math]::Cos($rad)
    $sinR = [math]::Sin($rad)

    $padMatches = [regex]::Matches($body, '(?s)\(pad\s+"([^"]*)"\s+(thru_hole|smd|np_thru_hole)\s+[^\n]+(.*?)\(uuid\s+"[^"]+"\)\s*\)')
    foreach ($pm in $padMatches) {
        $pnum = $pm.Groups[1].Value
        $ptype = $pm.Groups[2].Value
        $pbody = $pm.Groups[3].Value

        $pnetMatch = [regex]::Match($pbody, '\(net\s+"([^"]+)"\)')
        if (-not $pnetMatch.Success) { continue }
        $pnet = $pnetMatch.Groups[1].Value

        $patMatch = [regex]::Match($pbody, '\(at\s+([-0-9.]+)\s+([-0-9.]+)')
        if (-not $patMatch.Success) { continue }
        $lx = [double]$patMatch.Groups[1].Value
        $ly = [double]$patMatch.Groups[2].Value

        $pszMatch = [regex]::Match($pbody, '\(size\s+([-0-9.]+)\s+([-0-9.]+)\)')
        $pw = if ($pszMatch.Success) { [double]$pszMatch.Groups[1].Value } else { 0.0 }
        $ph = if ($pszMatch.Success) { [double]$pszMatch.Groups[2].Value } else { 0.0 }
        if ([math]::Abs([math]::Abs($frotDeg % 180) - 90) -lt 1.0) {
            $tmp = $pw; $pw = $ph; $ph = $tmp
        }

        $wx = Round-Coord ($fx + $lx * $cosR + $ly * $sinR)
        $wy = Round-Coord ($fy - $lx * $sinR + $ly * $cosR)

        $layers = @()
        if ($ptype -eq "thru_hole") {
            $layers = @("F.Cu", "B.Cu")
        } else {
            $plMatch = [regex]::Match($pbody, '\(layers\s+([^)]+)\)')
            if ($plMatch.Success) {
                if ($plMatch.Groups[1].Value -match '"F\.Cu"') { $layers += "F.Cu" }
                if ($plMatch.Groups[1].Value -match '"B\.Cu"') { $layers += "B.Cu" }
            }
        }

        $padObj = [PSCustomObject]@{
            Ref    = $ref
            Pad    = $pnum
            Key    = "$ref.$pnum"
            Net    = $pnet
            X      = $wx
            Y      = $wy
            W      = $pw
            H      = $ph
            Layers = $layers
        }
        $padLookup[$padObj.Key] = $padObj
        if (-not $padsByNet.ContainsKey($pnet)) { $padsByNet[$pnet] = [System.Collections.ArrayList]::new() }
        [void]$padsByNet[$pnet].Add($padObj)
    }
}

# 2. Parse vias
$viasByNet = @{}
$viaMatches = [regex]::Matches($text, '\(via\s+\(at\s+([-0-9.]+)\s+([-0-9.]+)\)\s+\(size\s+[-0-9.]+\)\s+\(drill\s+[-0-9.]+\)\s+\(layers\s+([^)]+)\)\s+\(net\s+"([^"]+)"\)')
foreach ($vm in $viaMatches) {
    $vx = Round-Coord ([double]$vm.Groups[1].Value)
    $vy = Round-Coord ([double]$vm.Groups[2].Value)
    $vnet = $vm.Groups[4].Value
    if (-not $viasByNet.ContainsKey($vnet)) { $viasByNet[$vnet] = [System.Collections.ArrayList]::new() }
    [void]$viasByNet[$vnet].Add([PSCustomObject]@{ X = $vx; Y = $vy; Net = $vnet })
}

# 3. Parse segments
$segsByNet = @{}
$segMatches = [regex]::Matches($text, '\(segment\s+\(start\s+([-0-9.]+)\s+([-0-9.]+)\)\s+\(end\s+([-0-9.]+)\s+([-0-9.]+)\)\s+\(width\s+([-0-9.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)')
foreach ($sm in $segMatches) {
    $seg = [PSCustomObject]@{
        X1    = Round-Coord ([double]$sm.Groups[1].Value)
        Y1    = Round-Coord ([double]$sm.Groups[2].Value)
        X2    = Round-Coord ([double]$sm.Groups[3].Value)
        Y2    = Round-Coord ([double]$sm.Groups[4].Value)
        Width = [double]$sm.Groups[5].Value
        Layer = $sm.Groups[6].Value
        Net   = $sm.Groups[7].Value
    }
    if (-not $segsByNet.ContainsKey($seg.Net)) { $segsByNet[$seg.Net] = [System.Collections.ArrayList]::new() }
    [void]$segsByNet[$seg.Net].Add($seg)
}

$failures = [System.Collections.ArrayList]::new()

# 4. Check for collinear overlapping / backtracking segments on the same net and layer
foreach ($net in ($segsByNet.Keys | Sort-Object)) {
    $list = $segsByNet[$net]
    for ($i = 0; $i -lt $list.Count; $i++) {
        $a = $list[$i]
        $lenA = Dist2D $a.X1 $a.Y1 $a.X2 $a.Y2
        if ($lenA -le $tol) { continue }
        $uxA = ($a.X2 - $a.X1) / $lenA
        $uyA = ($a.Y2 - $a.Y1) / $lenA

        for ($j = $i + 1; $j -lt $list.Count; $j++) {
            $b = $list[$j]
            if ($a.Layer -ne $b.Layer) { continue }
            $lenB = Dist2D $b.X1 $b.Y1 $b.X2 $b.Y2
            if ($lenB -le $tol) { continue }
            $uxB = ($b.X2 - $b.X1) / $lenB
            $uyB = ($b.Y2 - $b.Y1) / $lenB

            # Parallel check (|cross| ~ 0)
            $cross = [math]::Abs($uxA * $uyB - $uyA * $uxB)
            if ($cross -gt 0.01) { continue }

            # Collinear check (perpendicular distance from b.start to line a)
            $perp = [math]::Abs(($b.X1 - $a.X1) * $uyA - ($b.Y1 - $a.Y1) * $uxA)
            if ($perp -gt $tol) { continue }

            # Project b endpoints onto a's axis [0, lenA]
            $t1 = ($b.X1 - $a.X1) * $uxA + ($b.Y1 - $a.Y1) * $uyA
            $t2 = ($b.X2 - $a.X1) * $uxA + ($b.Y2 - $a.Y1) * $uyA
            $bMin = [math]::Min($t1, $t2)
            $bMax = [math]::Max($t1, $t2)
            $overlap = [math]::Min($lenA, $bMax) - [math]::Max(0.0, $bMin)
            if ($overlap -gt $tol) {
                $msg = "OVERLAP [$net on $($a.Layer)]: ($($a.X1),$($a.Y1))->($($a.X2),$($a.Y2)) [w=$($a.Width)] overlaps ($($b.X1),$($b.Y1))->($($b.X2),$($b.Y2)) [w=$($b.Width)] by $([math]::Round($overlap, 3)) mm"
                [void]$failures.Add($msg)
            }
        }
    }
}

# 5. Build widest-bottleneck path checker for a given net
function Test-EndToEndWidth {
    param(
        [string]$Net,
        [string]$FromPad,
        [string]$ToPad,
        [double]$MinWidth
    )

    if (-not $padLookup.ContainsKey($FromPad)) {
        return [PSCustomObject]@{ Ok = $false; Message = "Pad $FromPad not found in PCB" }
    }
    if (-not $padLookup.ContainsKey($ToPad)) {
        return [PSCustomObject]@{ Ok = $false; Message = "Pad $ToPad not found in PCB" }
    }
    $pFrom = $padLookup[$FromPad]
    $pTo = $padLookup[$ToPad]
    if ($pFrom.Net -ne $Net -or $pTo.Net -ne $Net) {
        return [PSCustomObject]@{ Ok = $false; Message = "Pad net mismatch ($FromPad=$($pFrom.Net), $ToPad=$($pTo.Net), expected $Net)" }
    }
    if (-not $segsByNet.ContainsKey($Net)) {
        return [PSCustomObject]@{ Ok = $false; Message = "No segments found on net $Net" }
    }

    $rawSegs = $segsByNet[$Net]

    # Collect all candidate vertices per layer (segment endpoints, pads, vias) to split T-junctions
    $vertsByLayer = @{ "F.Cu" = [System.Collections.ArrayList]::new(); "B.Cu" = [System.Collections.ArrayList]::new() }
    foreach ($s in $rawSegs) {
        if ($vertsByLayer.ContainsKey($s.Layer)) {
            [void]$vertsByLayer[$s.Layer].Add(@($s.X1, $s.Y1))
            [void]$vertsByLayer[$s.Layer].Add(@($s.X2, $s.Y2))
        }
    }
    if ($padsByNet.ContainsKey($Net)) {
        foreach ($p in $padsByNet[$Net]) {
            foreach ($l in $p.Layers) {
                if ($vertsByLayer.ContainsKey($l)) { [void]$vertsByLayer[$l].Add(@($p.X, $p.Y)) }
            }
        }
    }
    if ($viasByNet.ContainsKey($Net)) {
        foreach ($v in $viasByNet[$Net]) {
            [void]$vertsByLayer["F.Cu"].Add(@($v.X, $v.Y))
            [void]$vertsByLayer["B.Cu"].Add(@($v.X, $v.Y))
        }
    }

    # Build adjacency list: nodeKey -> list of { To, Width, Desc }
    $adj = @{}
    function Add-Edge([string]$u, [string]$v, [double]$w, [string]$desc) {
        if (-not $adj.ContainsKey($u)) { $adj[$u] = [System.Collections.ArrayList]::new() }
        if (-not $adj.ContainsKey($v)) { $adj[$v] = [System.Collections.ArrayList]::new() }
        [void]$adj[$u].Add([PSCustomObject]@{ To = $v; Width = $w; Desc = $desc })
        [void]$adj[$v].Add([PSCustomObject]@{ To = $u; Width = $w; Desc = $desc })
    }

    # Split each segment at any interior vertex on the same layer
    foreach ($s in $rawSegs) {
        $pts = [System.Collections.ArrayList]::new()
        [void]$pts.Add([PSCustomObject]@{ X = $s.X1; Y = $s.Y1; D = 0.0 })
        $segLen = Dist2D $s.X1 $s.Y1 $s.X2 $s.Y2
        [void]$pts.Add([PSCustomObject]@{ X = $s.X2; Y = $s.Y2; D = $segLen })

        if ($vertsByLayer.ContainsKey($s.Layer)) {
            foreach ($v in $vertsByLayer[$s.Layer]) {
                if (Point-On-Segment-Interior $v[0] $v[1] $s.X1 $s.Y1 $s.X2 $s.Y2 $tol) {
                    $d = Dist2D $s.X1 $s.Y1 $v[0] $v[1]
                    [void]$pts.Add([PSCustomObject]@{ X = $v[0]; Y = $v[1]; D = $d })
                }
            }
        }

        $ordered = $pts | Sort-Object D
        for ($k = 0; $k -lt ($ordered.Count - 1); $k++) {
            $a = $ordered[$k]
            $b = $ordered[$k + 1]
            if ((Dist2D $a.X $a.Y $b.X $b.Y) -le $tol) { continue }
            $ku = Point-Key $s.Layer $a.X $a.Y
            $kv = Point-Key $s.Layer $b.X $b.Y
            $desc = "($($a.X),$($a.Y))->($($b.X),$($b.Y)) [$($s.Layer), w=$($s.Width)mm]"
            Add-Edge $ku $kv $s.Width $desc
        }
    }

    # Bridge layers at thru-hole pads and vias (infinite width)
    $inf = 9999.0
    if ($padsByNet.ContainsKey($Net)) {
        foreach ($p in $padsByNet[$Net]) {
            if ($p.Layers.Count -gt 1) {
                $kf = Point-Key "F.Cu" $p.X $p.Y
                $kb = Point-Key "B.Cu" $p.X $p.Y
                Add-Edge $kf $kb $inf "TH pad $($p.Key)"
            }
        }
    }
    if ($viasByNet.ContainsKey($Net)) {
        foreach ($v in $viasByNet[$Net]) {
            $kf = Point-Key "F.Cu" $v.X $v.Y
            $kb = Point-Key "B.Cu" $v.X $v.Y
            Add-Edge $kf $kb $inf "Via ($($v.X),$($v.Y))"
        }
    }
    if ($padsByNet.ContainsKey($Net)) {
        foreach ($p in $padsByNet[$Net]) {
            if ($p.W -le 0 -or $p.H -le 0) { continue }
            $hw = $p.W / 2.0 + $tol
            $hh = $p.H / 2.0 + $tol
            foreach ($s in $rawSegs) {
                if ($p.Layers -notcontains $s.Layer) { continue }
                $pk = Point-Key $s.Layer $p.X $p.Y
                foreach ($ep in @(@($s.X1, $s.Y1), @($s.X2, $s.Y2))) {
                    if (([math]::Abs($ep[0] - $p.X) -le $hw) -and ([math]::Abs($ep[1] - $p.Y) -le $hh)) {
                        $ek = Point-Key $s.Layer $ep[0] $ep[1]
                        if ($ek -ne $pk) { Add-Edge $pk $ek $inf "Pad $($p.Key) copper" }
                    }
                }
            }
        }
    }

    # Widest-bottleneck Dijkstra from pFrom to pTo
    $best = @{}
    $prev = @{}
    $prevEdge = @{}
    $visited = @{}
    $startNodes = @($pFrom.Layers | ForEach-Object { Point-Key $_ $pFrom.X $pFrom.Y })
    $targetSet = @{}
    foreach ($l in $pTo.Layers) { $targetSet[(Point-Key $l $pTo.X $pTo.Y)] = $true }

    foreach ($sn in $startNodes) { $best[$sn] = $inf }

    while ($true) {
        $u = $null
        $uVal = -1.0
        foreach ($k in $best.Keys) {
            if (-not $visited.ContainsKey($k) -and $best[$k] -gt $uVal) {
                $u = $k
                $uVal = $best[$k]
            }
        }
        if ($null -eq $u -or $uVal -le 0.0) { break }
        $visited[$u] = $true
        if ($targetSet.ContainsKey($u)) {
            # Reconstruct bottleneck edges
            $thinEdges = [System.Collections.ArrayList]::new()
            $cur = $u
            while ($prev.ContainsKey($cur)) {
                $e = $prevEdge[$cur]
                if ($e.Width -lt $MinWidth) { [void]$thinEdges.Add($e.Desc) }
                $cur = $prev[$cur]
            }
            if ($uVal -lt $MinWidth) {
                return [PSCustomObject]@{
                    Ok      = $false
                    Message = "WIDTH VIOLATION [$Net] $FromPad -> $ToPad : bottleneck=${uVal}mm < required ${MinWidth}mm; narrow segment(s): $($thinEdges -join '; ')"
                }
            }
            return [PSCustomObject]@{
                Ok      = $true
                Message = "OK [$Net] $FromPad -> $ToPad : min width ${uVal}mm >= ${MinWidth}mm"
            }
        }
        if ($adj.ContainsKey($u)) {
            foreach ($edge in $adj[$u]) {
                $cand = [math]::Min($uVal, $edge.Width)
                if ((-not $best.ContainsKey($edge.To)) -or ($cand -gt $best[$edge.To])) {
                    $best[$edge.To] = $cand
                    $prev[$edge.To] = $u
                    $prevEdge[$edge.To] = $edge
                }
            }
        }
    }

    return [PSCustomObject]@{
        Ok      = $false
        Message = "DISCONNECTED [$Net] $FromPad -> $ToPad : no routed copper path found"
    }
}

# 6. High-current end-to-end path specifications for the controller carrier PCB
$requiredPaths = @(
    @{ Net = "/+12V_RAW";    From = "J1.8"; To = "J3.1"; Min = 1.5 },
    @{ Net = "/+12V_RAW";    From = "J1.8"; To = "Q1.1"; Min = 1.5 },
    @{ Net = "/+12V_RAW";    From = "J1.8"; To = "Q1.2"; Min = 1.5 },
    @{ Net = "/+12V_RAW";    From = "J1.8"; To = "Q1.3"; Min = 1.5 },
    @{ Net = "/+12V_RAW";    From = "J1.8"; To = "JP2.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "JP2.2"; To = "J4.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "Q1.5"; To = "J4.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "Q1.6"; To = "J4.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "Q1.7"; To = "J4.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "Q1.8"; To = "J4.1"; Min = 1.5 },
    @{ Net = "/+12V_SCREEN"; From = "Q1.5"; To = "D3.1"; Min = 1.5 },
    @{ Net = "/+5V_MOTOR";   From = "J3.3"; To = "C5.1"; Min = 1.5 },
    @{ Net = "/+5V_MOTOR";   From = "J3.3"; To = "C7.1"; Min = 1.5 },
    @{ Net = "/+5V_MOTOR";   From = "J3.3"; To = "U2.1"; Min = 1.5 },
    @{ Net = "/MOTOR_A_POS"; From = "U2.7"; To = "J1.1"; Min = 1.5 },
    @{ Net = "/MOTOR_A_NEG"; From = "U2.8"; To = "J1.2"; Min = 1.5 }
)

Write-Host "Verifying end-to-end trace widths and overlaps in $PcbPath ..."
foreach ($req in $requiredPaths) {
    $res = Test-EndToEndWidth -Net $req.Net -FromPad $req.From -ToPad $req.To -MinWidth $req.Min
    if ($res.Ok) {
        Write-Host "  [PASS] $($res.Message)"
    } else {
        Write-Host "  [FAIL] $($res.Message)"
        [void]$failures.Add($res.Message)
    }
}

if ($failures.Count -gt 0) {
    Write-Host "`nFAILED with $($failures.Count) trace width / overlap issue(s):"
    foreach ($f in $failures) { Write-Host "  - $f" }
    exit 1
}

Write-Host "`nPASS: All $($requiredPaths.Count) end-to-end high-current paths meet minimum width with 0 overlapping segments."
exit 0
