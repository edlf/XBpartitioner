#define NOMINMAX
#include "job_runner.hpp"

#include <atomic>
#include <exception>
#include <mutex>
#include <thread>

namespace fatxgui
{

struct Job : public JobProgress
{
    std::string title;
    std::atomic<int> percent{-1}; // -1 until the work reports any
    std::atomic<bool> finished{false};
    bool writes = false;          // Closing the window waits for it
    std::atomic<bool> cancel{false};
    std::atomic<uint64_t> done_bytes{0};
    std::atomic<uint64_t> total_bytes{0};
    std::unique_ptr<JobWork> work;
    std::thread thread;
    std::mutex stage_mutex;
    std::string failure; // What Run() threw; read once finished
    std::string stage; // What it's doing, from the worker thread

    void Update(int value) override
    {
        percent = value;
    }
    void Stage(const std::string &text) override
    {
        std::lock_guard<std::mutex> lock(stage_mutex);
        stage = text;
    }
    void Transfer(uint64_t done, uint64_t total) override
    {
        done_bytes = done;
        total_bytes = total;
    }
    bool Cancelled() const override
    {
        return cancel;
    }
    std::string CurrentStage()
    {
        std::lock_guard<std::mutex> lock(stage_mutex);
        return stage;
    }
};

namespace
{

// The worker thread; wake gets the UI thread to collect it
void run_job(Job *job, const JobWake *wake)
{
    try
    {
        job->work->Run(*job);
    }
    catch (const std::exception &error)
    {
        job->failure = std::string("Stopped: ") + error.what();
    }
    job->finished = true;
    (*wake)();
}

} // namespace

void show_stage(FatxProgress &progress, const std::string &stage)
{
    JobProgress *job = dynamic_cast<JobProgress *>(&progress);
    if (job != nullptr)
    {
        job->Stage(stage);
    }
}

void show_transfer(FatxProgress &progress, uint64_t done, uint64_t total)
{
    JobProgress *job = dynamic_cast<JobProgress *>(&progress);
    if (job != nullptr)
    {
        job->Transfer(done, total);
    }
}

bool is_cancelled(FatxProgress &progress)
{
    const JobProgress *job = dynamic_cast<const JobProgress *>(&progress);
    return job != nullptr && job->Cancelled();
}

void JobRunner::Cancel()
{
    if (m_job && m_job->work->Cancellable())
    {
        m_job->cancel = true;
    }
}

JobRunner::JobRunner(JobWake wake, JobFailure failure) : m_wake(std::move(wake)), m_failure(std::move(failure)), m_close_refused(false)
{
}

JobRunner::~JobRunner()
{
    if (m_job && m_job->thread.joinable())
    {
        m_job->thread.join();
    }
}

void JobRunner::Start(const std::string &title, bool writes, std::unique_ptr<JobWork> work)
{
    m_job = std::make_unique<Job>();
    m_job->title = title;
    m_job->writes = writes;
    m_job->work = std::move(work);
    m_job->thread = std::thread(run_job, m_job.get(), &m_wake);
}

bool JobRunner::CollectFinished()
{
    if (!m_job || !m_job->finished)
    {
        return false;
    }
    m_job->thread.join();
    std::unique_ptr<Job> done = std::move(m_job);
    m_close_refused = false;
    if (!done->failure.empty())
    {
        m_failure(done->failure);
        return true;
    }
    done->work->OnFinished();
    return true;
}

bool JobRunner::CanClose()
{
    if (m_job && m_job->writes)
    {
        m_close_refused = true;
        return false;
    }
    return true;
}

JobStatus JobRunner::Status() const
{
    return JobStatus{m_job->title,
                     m_job->percent,
                     m_job->CurrentStage(),
                     m_job->writes,
                     m_close_refused,
                     m_job->work->Cancellable(),
                     m_job->cancel,
                     m_job->done_bytes,
                     m_job->total_bytes};
}

} // namespace fatxgui
