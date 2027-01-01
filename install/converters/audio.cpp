// The audio converter (docs/native_install.md 2.6, docs/native_audio.md 5): the two sound projects to
// audio/project.json and every wave bank to its bank json and one wav per entry. A whole converter: it reads the loose
// wave banks itself, after the caff converters. The work is audio/audio_install.cpp's.

#include "install/audio/audio_install.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr std::string_view kTypes[] = {"xcuelist", "xwavebank", "xwavebankloc"};

WholeResult Run(const WholeWork& work) {
  audio::AudioOptions options;
  options.languages = work.options.languages;
  options.jobs = work.options.jobs;
  options.queue_bytes = work.options.queue_bytes;
  options.stop = work.options.stop;
  options.progress = [&work](double done) { work.progress.Update(done); };
  audio::AudioResult result = audio::InstallAudio(work.source, work.index, work.content, options, work.previous, work.run);
  return {std::move(result.outputs), std::move(result.problems), std::move(result.summary), std::move(result.asset_files)};
}

}  // namespace

extern const Converter kAudioConverter;
const Converter kAudioConverter{
    .name = audio::kAudioConverter,
    .option = "audio",
    .version = audio::kAudioConverterVersion,
    .types = kTypes,
    .run = Run,
};

}  // namespace detip::install
