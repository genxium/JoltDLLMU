using Google.Protobuf;
using JoltCSharp;
using jtshared;

PbPrimitives pbPrimitives = new PbPrimitives();
PrimitiveConsts primitiveConsts = pbPrimitives.getUnderlying();

var configConsts = new ConfigConsts { };
configConsts.CharacterConfigs.Add(new PbCharacters(primitiveConsts).getUnderlying());
configConsts.SkillConfigs.Add(new PbSkills(primitiveConsts).getUnderlying());
configConsts.BuffConfigs.Add(new PbBuffs(primitiveConsts).getUnderlying());
configConsts.DebuffConfigs.Add(new PbDebuffs(primitiveConsts).getUnderlying());
configConsts.TriggerConfigs.Add(new PbTriggers(primitiveConsts).getUnderlying());
configConsts.TrapConfigs.Add(new PbTraps(primitiveConsts).getUnderlying());
configConsts.PickableConfigs.Add(new PbPickables(primitiveConsts).getUnderlying());

var outputDir = Environment.GetEnvironmentVariable("UNITY_RT_PLUGINS_OUTPATH");
Console.WriteLine($"outputDir={outputDir}");
if (null == outputDir) return;

Console.WriteLine($"DefaultBackendInputBufferSize={pbPrimitives.getUnderlying().DefaultBackendInputBufferSize}");
WriteIfChanged(Path.Combine(outputDir, "PrimitiveConsts.pb"), pbPrimitives.getUnderlying());


CharacterConfig bladeGirl;
configConsts.CharacterConfigs.TryGetValue(PbPrimitives.SPECIES_BLADEGIRL, out bladeGirl);
Console.WriteLine($"BladeGirl CapsuleRadius={bladeGirl.CapsuleRadius}");
WriteIfChanged(Path.Combine(outputDir, "ConfigConsts.pb"), configConsts);

// Rewriting an identical file would still bump its mtime and make Unity reimport it.
static void WriteIfChanged(string path, IMessage message) {
    var bytes = message.ToByteArray();
    if (File.Exists(path) && File.ReadAllBytes(path).AsSpan().SequenceEqual(bytes)) {
        Console.WriteLine(Path.GetFileName(path) + " unchanged");
        return;
    }
    File.WriteAllBytes(path, bytes);
    Console.WriteLine("Wrote " + Path.GetFileName(path));
}
