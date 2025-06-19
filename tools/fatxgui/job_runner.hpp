#ifndef FATXGUI_JOB_RUNNER_HPP_
#define FATXGUI_JOB_RUNNER_HPP_

// Slow work runs on a worker thread, one job at a time, behind a progress window

#ifdef _WIN32
#include <windows.h>
#endif

#include <functional>
#include <memory>
#include <string>

#include "fatx_check.hpp"

namespace fatxgui
{

// Progress that can also say what's being done, how much was copied, and
// whether the user asked to stop
class JobProgress : public FatxProgress
{
  public:
    virtual void Stage(const std::string &stage) = 0;
    virtual void Transfer(uint64_t done, uint64_t total) = 0;
    virtual bool Cancelled() const = 0;
};

// These do nothing (or say no) unless progress is a job's, or part of one
void show_stage(FatxProgress &progress, const std::string &stage);
void show_transfer(FatxProgress &progress, uint64_t done, uint64_t total);
bool is_cancelled(FatxProgress &progress);

// A job's work: Run on the worker thread, reporting its progress, then
// OnFinished on the UI thread (which may start the next job)
class JobWork
{
  public:
    virtual ~JobWork() = default;
    virtual void Run(FatxProgress &progress) = 0;
    virtual void OnFinished()
    {
    }
    // True if Run() watches for is_cancelled() and stops cleanly
    virtual bool Cancellable() const
    {
        return false;
    }
};

struct Job; // job_runner.cpp

#ifdef _WIN32
// Posted to the main window when what it shows may be out of date: a job
// finished, or another window started something
const UINT WM_FATXGUI_SYNC = WM_APP + 1;
#endif

// Called on the worker thread once a job's work is done: it must get the UI
// thread to call CollectFinished() (Windows posts WM_FATXGUI_SYNC)
using JobWake = std::function<void()>;

// Called on the UI thread instead of the work's OnFinished() when its Run()
// threw: nothing that relies on it having worked may follow. why: what().
using JobFailure = std::function<void(const std::string &why)>;

// What the progress window shows
struct JobStatus
{
    std::string title;
    int percent;       // -1 until the work reports any
    std::string stage; // Empty if the work doesn't say
    bool writes;
    bool close_refused;
    bool cancellable;
    bool cancelling;
    uint64_t done_bytes;
    uint64_t total_bytes; // 0 unless the work is copying
};

// Runs one job at a time
class JobRunner
{
  public:
    JobRunner(JobWake wake, JobFailure failure);
    ~JobRunner();
    JobRunner(const JobRunner &) = delete;
    JobRunner &operator=(const JobRunner &) = delete;

    void Start(const std::string &title, bool writes, std::unique_ptr<JobWork> work);

    bool Busy() const
    {
        return m_job != nullptr;
    }

    // On the UI thread, once the work is done: its OnFinished (or the
    // JobFailure), which may
    // start the next job. False if none had finished.
    bool CollectFinished();

    // False while a job writes; the progress window then says so
    bool CanClose();

    // Asks a cancellable job to stop
    void Cancel();

    // Only while Busy()
    JobStatus Status() const;

  private:
    const JobWake m_wake;
    const JobFailure m_failure;
    std::unique_ptr<Job> m_job;
    bool m_close_refused;
};

// Maps 0-100 onto part of an outer progress
class SubProgress : public JobProgress
{
  public:
    SubProgress(FatxProgress &outer, int from, int to) : m_outer(outer), m_from(from), m_to(to)
    {
    }
    void Update(int value) override
    {
        m_outer.Update(m_from + (m_to - m_from) * value / 100);
    }
    void Stage(const std::string &stage) override
    {
        show_stage(m_outer, stage);
    }
    void Transfer(uint64_t done, uint64_t total) override
    {
        show_transfer(m_outer, done, total);
    }
    bool Cancelled() const override
    {
        return is_cancelled(m_outer);
    }

  private:
    FatxProgress &m_outer;
    int m_from;
    int m_to;
};

} // namespace fatxgui

#endif // FATXGUI_JOB_RUNNER_HPP_
