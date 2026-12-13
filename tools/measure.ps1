param([int]$Seconds=65)
$ErrorActionPreference='Stop'
$p = Get-Process -Name LumenClock
if (@($p).Count -ne 1) { throw 'Run exactly one clock.' }
$initial = $p.TotalProcessorTime.TotalMilliseconds
$start = Get-Date
$previous = $initial
$observations = for ($i=0; $i -le $Seconds; $i++) {
    $p.Refresh()
    if ($p.HasExited) { throw 'Clock exited' }
    $now=$p.TotalProcessorTime.TotalMilliseconds
    [pscustomobject]@{
        Time=(Get-Date -Format 'HH:mm:ss.fff')
        CPUms=$now-$previous
        WorkingSetMiB=[math]::Round($p.WorkingSet64/1MB,2)
        PrivateMiB=[math]::Round($p.PrivateMemorySize64/1MB,2)
        Handles=$p.HandleCount
    }
    $previous=$now
    if ($i -lt $Seconds) {Start-Sleep -Seconds 1}
}
$elapsed=((Get-Date)-$start).TotalMilliseconds
$observations | Where-Object { $_.CPUms -gt 0 -or $_ -eq $observations[0] -or $_ -eq $observations[-1] } | Format-Table
[pscustomobject]@{
    DurationSec=[math]::Round($elapsed/1000,2)
    CPUms=$now-$initial
    MachineCPUPercent=[math]::Round(100*($now-$initial)/$elapsed/[Environment]::ProcessorCount,5)
    WorkingSetMiB=$observations.WorkingSetMiB | Measure-Object -Average | Select-Object -ExpandProperty Average
    PrivateMiB=$observations.PrivateMiB | Measure-Object -Average | Select-Object -ExpandProperty Average
} | Format-List
